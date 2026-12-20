#include "PromptTranslate.h"

#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>

#include <vector>

namespace {

struct Sense
{
    QString en;
    QString type; // v n adj adv prep art conj pron num
    QString singular; // n: inglês no singular (para "x de y")
};

struct Glossary
{
    QHash<QString, QList<Sense>> exact;  // minúsculas, com acento
    QHash<QString, QList<Sense>> folded; // minúsculas, sem acento
    QHash<QString, QString> phrases;     // frase sem acento → inglês
    QSet<QString> english;               // palavras inglesas que aparecem nas traduções
    int maxPhrase = 1;
    bool loaded = false;
};

QString fold(const QString& s)
{
    const QString d = s.toLower().normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(d.size());
    for (const QChar c : d)
        if (c.category() != QChar::Mark_NonSpacing)
            out += c;
    return out;
}

QString ptPlural(const QString& w)
{
    if (w.endsWith(QStringLiteral("ão")))
        return w.chopped(2) + QStringLiteral("ões");
    if (w.endsWith(QLatin1Char('s')) || w.endsWith(QLatin1Char('x')))
        return w;
    if (w.endsWith(QStringLiteral("al")))
        return w.chopped(1) + QStringLiteral("is");
    if (w.endsWith(QStringLiteral("el")))
        return w.chopped(2) + QStringLiteral("éis");
    if (w.endsWith(QStringLiteral("ol")))
        return w.chopped(2) + QStringLiteral("óis");
    if (w.endsWith(QStringLiteral("ul")))
        return w.chopped(1) + QStringLiteral("is");
    if (w.endsWith(QStringLiteral("il")))
        return w.chopped(1) + QLatin1Char('s');
    if (w.endsWith(QLatin1Char('m')))
        return w.chopped(1) + QStringLiteral("ns");
    if (w.endsWith(QLatin1Char('r')) || w.endsWith(QLatin1Char('z')) || w.endsWith(QLatin1Char('n')))
        return w + QStringLiteral("es");
    return w + QLatin1Char('s');
}

QString enPlural(const QString& w)
{
    static const QString vowels = QStringLiteral("aeiou");
    if (w.endsWith(QLatin1Char('s')) || w.endsWith(QLatin1Char('x')) || w.endsWith(QLatin1Char('z'))
        || w.endsWith(QStringLiteral("ch")) || w.endsWith(QStringLiteral("sh")))
        return w + QStringLiteral("es");
    if (w.size() > 1 && w.endsWith(QLatin1Char('y')) && !vowels.contains(w.at(w.size() - 2)))
        return w.chopped(1) + QStringLiteral("ies");
    return w + QLatin1Char('s');
}

QStringList adjForms(const QString& w)
{
    if (w.endsWith(QLatin1Char('o')))
        return {w.chopped(1) + QLatin1Char('a'), w + QLatin1Char('s'), w.chopped(1) + QStringLiteral("as")};
    return {ptPlural(w)};
}

struct Builder
{
    struct Entry
    {
        QString form;
        Sense sense;
    };
    std::vector<Entry> explicitForms, generatedForms;
    QStringList phraseLines;

    void add(const QString& form, const Sense& s, bool generated)
    {
        (generated ? generatedForms : explicitForms).push_back({form.toLower(), s});
    }

    void verb(const QStringList& f)
    {
        // v infinitivo base ing 3s [extras]
        if (f.size() < 5)
            return;
        const QString inf = f[1].toLower();
        const QString base = f[2], ing = f[3], s3 = f[4];
        add(inf, {base, QStringLiteral("v"), {}}, false);
        QSet<QString> provided;
        if (f.size() > 5) {
            for (const QString& item : f[5].split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                const int colon = item.indexOf(QLatin1Char(':'));
                if (colon <= 0)
                    continue;
                const QString form = item.left(colon).trimmed();
                QString tag = item.mid(colon + 1).trimmed();
                QString literal;
                const int eq = tag.indexOf(QLatin1Char('='));
                if (eq >= 0) {
                    literal = tag.mid(eq + 1);
                    tag = tag.left(eq);
                }
                provided.insert(tag);
                const QString en = !literal.isEmpty() ? literal
                                   : tag == QStringLiteral("ger") ? ing
                                   : tag == QStringLiteral("3s")  ? s3
                                                                  : base;
                add(form, {en, QStringLiteral("v"), {}}, false);
            }
        }
        if (inf.size() < 3)
            return;
        const QString end = inf.right(2);
        const QString stem = inf.chopped(2);
        QString ger, third, plural;
        if (end == QStringLiteral("ar")) {
            ger = stem + QStringLiteral("ando");
            if (inf.endsWith(QStringLiteral("ear"))) {
                third = inf.chopped(3) + QStringLiteral("eia");
                plural = inf.chopped(3) + QStringLiteral("eiam");
            } else {
                third = stem + QLatin1Char('a');
                plural = stem + QStringLiteral("am");
            }
        } else if (end == QStringLiteral("er") || end == QStringLiteral("ir")) {
            ger = stem + (end == QStringLiteral("er") ? QStringLiteral("endo") : QStringLiteral("indo"));
            third = stem + QLatin1Char('e');
            plural = stem + QStringLiteral("em");
        } else {
            return;
        }
        if (!provided.contains(QStringLiteral("ger")))
            add(ger, {ing, QStringLiteral("v"), {}}, true);
        if (!provided.contains(QStringLiteral("3s")))
            add(third, {s3, QStringLiteral("v"), {}}, true);
        if (!provided.contains(QStringLiteral("base")))
            add(plural, {base, QStringLiteral("v"), {}}, true);
    }

    void line(const QString& raw)
    {
        const QString l = raw.trimmed();
        if (l.isEmpty() || l.startsWith(QLatin1Char('#')))
            return;
        const QStringList f = raw.split(QLatin1Char('\t'));
        if (f.size() < 3)
            return;
        const QString type = f[0].trimmed();
        if (type == QStringLiteral("v")) {
            verb(f);
        } else if (type == QStringLiteral("n")) {
            const QString pt = f[1], en = f[2];
            add(pt, {en, QStringLiteral("n"), en}, false);
            const bool given = f.size() >= 5;
            const QString ptPl = given ? f[3] : ptPlural(pt.toLower());
            const QString enPl = given ? f[4] : enPlural(en);
            if (ptPl.toLower() != pt.toLower())
                add(ptPl, {enPl, QStringLiteral("n"), en}, !given);
        } else if (type == QStringLiteral("adj")) {
            const QString pt = f[1], en = f[2];
            add(pt, {en, QStringLiteral("adj"), {}}, false);
            for (int i = 3; i < f.size(); ++i)
                for (const QString& form : f[i].split(QLatin1Char(','), Qt::SkipEmptyParts))
                    add(form.trimmed(), {en, QStringLiteral("adj"), {}}, false);
            for (const QString& form : adjForms(pt.toLower()))
                add(form, {en, QStringLiteral("adj"), {}}, true);
        } else if (type == QStringLiteral("frase")) {
            phraseLines << f[1] + QLatin1Char('\t') + f[2];
        } else {
            add(f[1], {f[2], type, {}}, false);
        }
    }

    Glossary build() const
    {
        Glossary g;
        QStringList order;
        QSet<QString> blocked; // formas com sentido explícito que não é substantivo: forma gerada não entra
        auto insert = [&](const QString& form, const Sense& s) {
            QList<Sense>& list = g.exact[form];
            if (list.isEmpty())
                order << form;
            for (const Sense& other : list)
                if (other.type == s.type)
                    return; // a primeira entrada do mesmo tipo ganha
            list << s;
        };
        for (const Entry& e : explicitForms) {
            insert(e.form, e.sense);
            if (e.sense.type != QStringLiteral("n"))
                blocked.insert(e.form);
        }
        for (const Entry& e : generatedForms)
            if (!blocked.contains(e.form))
                insert(e.form, e.sense);
        for (const QString& form : order) {
            QList<Sense>& list = g.folded[fold(form)];
            for (const Sense& s : g.exact.value(form)) {
                bool dup = false;
                for (const Sense& other : list)
                    dup = dup || other.type == s.type;
                if (!dup)
                    list << s;
            }
        }
        auto learnEnglish = [&](const QString& en) {
            for (const QString& w : en.toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts))
                g.english.insert(w);
        };
        for (const QString& form : order)
            for (const Sense& s : g.exact.value(form))
                learnEnglish(s.en);
        for (const QString& p : phraseLines) {
            const QString pt = p.section(QLatin1Char('\t'), 0, 0);
            const QString en = p.section(QLatin1Char('\t'), 1);
            const QStringList words = fold(pt).split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (words.size() < 2 || words.size() > 6)
                continue;
            const QString key = words.join(QLatin1Char(' '));
            if (!g.phrases.contains(key))
                g.phrases.insert(key, en);
            g.maxPhrase = std::max(g.maxPhrase, int(words.size()));
            learnEnglish(en);
        }
        g.english.remove(QStringLiteral("-"));
        g.loaded = !g.exact.isEmpty();
        return g;
    }
};

const Glossary& glossary()
{
    static const Glossary g = [] {
        Builder b;
        QFile file(QStringLiteral(":/studio/glossario_pt_en.tsv"));
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            in.setEncoding(QStringConverter::Utf8);
            while (!in.atEnd())
                b.line(in.readLine());
        }
        return b.build();
    }();
    return g;
}

struct Piece
{
    QString lead, core, trail;
};

Piece splitPunctuation(const QString& raw)
{
    int a = 0, b = raw.size();
    while (a < b && !raw.at(a).isLetterOrNumber())
        ++a;
    while (b > a && !raw.at(b - 1).isLetterOrNumber())
        --b;
    return {raw.left(a), raw.mid(a, b - a), raw.mid(b)};
}

struct Out
{
    QString lead, text, trail, type, src, singular;
};

const Sense& pick(const QList<Sense>& senses, const QString& prev)
{
    QStringList prefs;
    if (prev == QStringLiteral("art") || prev == QStringLiteral("num") || prev == QStringLiteral("adj")
        || prev == QStringLiteral("prep"))
        prefs = {QStringLiteral("n"), QStringLiteral("adj")};
    else if (prev == QStringLiteral("n"))
        prefs = {QStringLiteral("adj"), QStringLiteral("v")};
    else
        prefs = {QStringLiteral("v")};
    for (const QString& t : prefs)
        for (const Sense& s : senses)
            if (s.type == t)
                return s;
    return senses.first();
}

QString phraseType(const QString& en)
{
    static const QSet<QString> tails{QStringLiteral("the"), QStringLiteral("a"),      QStringLiteral("an"),
                                     QStringLiteral("of"),  QStringLiteral("to"),     QStringLiteral("from"),
                                     QStringLiteral("toward"), QStringLiteral("near"), QStringLiteral("behind"),
                                     QStringLiteral("inside"), QStringLiteral("through"), QStringLiteral("around"),
                                     QStringLiteral("before"), QStringLiteral("after"), QStringLiteral("with")};
    return tails.contains(en.section(QLatin1Char(' '), -1)) ? QStringLiteral("prep") : QStringLiteral("frase");
}

bool isNumber(const QString& s)
{
    if (s.isEmpty())
        return false;
    for (const QChar c : s)
        if (!c.isDigit())
            return false;
    return true;
}

void addUnknown(QStringList& unknown, const QString& word)
{
    for (const QString& w : unknown)
        if (w.compare(word, Qt::CaseInsensitive) == 0)
            return;
    unknown << word;
}

} // namespace

PromptTranslation translatePrompt(const QString& portuguese)
{
    PromptTranslation result;
    static const QRegularExpression spaces(QStringLiteral("\\s+"));
    const QStringList raws = portuguese.split(spaces, Qt::SkipEmptyParts);
    std::vector<Piece> pieces;
    for (const QString& raw : raws) {
        Piece p = splitPunctuation(raw);
        if (p.core.isEmpty() && !pieces.empty())
            pieces.back().trail += raw; // pontuação solta fica colada na palavra anterior
        else
            pieces.push_back(p);
    }

    const Glossary& g = glossary();
    if (!g.loaded) {
        result.english = portuguese;
        for (const Piece& p : pieces)
            if (!p.core.isEmpty())
                addUnknown(result.unknown, p.core);
        return result;
    }

    std::vector<Out> out;
    QString prev;
    for (size_t i = 0; i < pieces.size();) {
        const Piece& p = pieces[i];
        if (p.core.isEmpty()) {
            out.push_back({p.lead, QString(), p.trail, QStringLiteral("punct"), {}, {}});
            ++i;
            continue;
        }
        // Frase mais longa primeiro.
        bool matched = false;
        const int maxLen = std::min<int>(g.maxPhrase, int(pieces.size() - i));
        for (int len = maxLen; len >= 2 && !matched; --len) {
            QStringList words;
            bool clean = true;
            for (int k = 0; k < len && clean; ++k) {
                const Piece& q = pieces[i + k];
                if (q.core.isEmpty() || (k > 0 && !q.lead.isEmpty()) || (k < len - 1 && !q.trail.isEmpty()))
                    clean = false;
                words << fold(q.core);
            }
            if (!clean)
                continue;
            const auto it = g.phrases.constFind(words.join(QLatin1Char(' ')));
            if (it == g.phrases.constEnd())
                continue;
            const QString type = phraseType(*it);
            out.push_back({p.lead, *it, pieces[i + len - 1].trail, type, it.key(), {}});
            prev = type;
            i += len;
            matched = true;
        }
        if (matched)
            continue;

        const QString lower = p.core.toLower();
        const QString key = fold(p.core);
        const QList<Sense>* senses = nullptr;
        if (const auto e = g.exact.constFind(lower); e != g.exact.constEnd())
            senses = &*e;
        else if (const auto f = g.folded.constFind(key); f != g.folded.constEnd())
            senses = &*f;
        if (senses && !senses->isEmpty()) {
            const Sense& s = pick(*senses, prev);
            if (s.en == QStringLiteral("-")) {
                if (!p.trail.isEmpty() && !out.empty())
                    out.back().trail += p.trail; // a palavra some; a pontuação fica
            } else {
                out.push_back({p.lead, s.en, p.trail, s.type, key, s.singular.isEmpty() ? s.en : s.singular});
                prev = s.type;
            }
        } else if (isNumber(p.core)) {
            out.push_back({p.lead, p.core, p.trail, QStringLiteral("num"), key, {}});
            prev = QStringLiteral("num");
        } else if (g.english.contains(lower)) {
            out.push_back({p.lead, p.core, p.trail, QStringLiteral("en"), key, {}});
            prev = QStringLiteral("en");
        } else {
            out.push_back({p.lead, p.core, p.trail, QStringLiteral("unknown"), key, {}});
            addUnknown(result.unknown, p.core);
            prev = QStringLiteral("unknown");
        }
        ++i;
    }

    // "espada de gelo" → "ice sword" (o segundo substantivo vai no singular: "chuva de flechas" → "arrow rain").
    for (size_t k = 0; k + 2 < out.size();) {
        Out& a = out[k];
        const Out& de = out[k + 1];
        const Out& b = out[k + 2];
        if (a.type == QStringLiteral("n") && de.src == QStringLiteral("de") && b.type == QStringLiteral("n")
            && a.trail.isEmpty() && de.lead.isEmpty() && de.trail.isEmpty() && b.lead.isEmpty()) {
            a.text = b.singular + QLatin1Char(' ') + a.text;
            a.singular = b.singular + QLatin1Char(' ') + a.singular;
            a.trail = b.trail;
            out.erase(out.begin() + qsizetype(k) + 1, out.begin() + qsizetype(k) + 3);
            continue; // "x de y de z": o resultado ainda pode juntar com o próximo
        }
        ++k;
    }
    // Substantivo seguido de adjetivos: os adjetivos vão para a frente ("espada grande" → "big sword").
    for (size_t k = 0; k < out.size(); ++k) {
        if (out[k].type != QStringLiteral("n") || !out[k].trail.isEmpty())
            continue;
        size_t j = k + 1;
        while (j < out.size() && out[j].type == QStringLiteral("adj") && out[j].lead.isEmpty()
               && out[j - 1].trail.isEmpty())
            ++j;
        if (j == k + 1)
            continue;
        const QString noun = out[k].text;
        for (size_t m = k; m + 1 < j; ++m) {
            out[m].text = out[m + 1].text;
            out[m].type = QStringLiteral("adj");
        }
        out[j - 1].text = noun;
        out[j - 1].type = QStringLiteral("n");
        k = j - 1;
    }
    // "a arrow" → "an arrow".
    for (size_t k = 0; k + 1 < out.size(); ++k) {
        Out& a = out[k];
        if (a.type != QStringLiteral("art") && a.type != QStringLiteral("prep") && a.type != QStringLiteral("frase"))
            continue;
        if (!(a.text == QStringLiteral("a") || a.text.endsWith(QStringLiteral(" a"))) || !a.trail.isEmpty())
            continue;
        const QString next = out[k + 1].text;
        if (!next.isEmpty() && QStringLiteral("aeiou").contains(next.at(0).toLower()))
            a.text += QLatin1Char('n');
    }

    QStringList words;
    for (const Out& o : out) {
        const QString w = o.lead + o.text + o.trail;
        if (!w.isEmpty())
            words << w;
    }
    result.english = words.join(QLatin1Char(' '));
    return result;
}

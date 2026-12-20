#pragma once

#include <QString>
#include <QStringList>

// Tradutor português → inglês sem internet, para o texto que vai ao PixelLab. Usa o glossário embutido
// ":/studio/glossario_pt_en.tsv" (verbos com formas geradas, substantivos, adjetivos, frases) e poucas regras:
// substantivo + adjetivo vira "adjetivo substantivo", "x de y" vira "y x", contrações viram preposição +
// artigo. Palavra que já é inglês conhecido passa sem aviso; palavra desconhecida passa como está e entra em
// unknown, para a pessoa corrigir o inglês antes de enviar.
struct PromptTranslation
{
    QString english;
    QStringList unknown; // palavras que o glossário não conhece, sem repetir
};

PromptTranslation translatePrompt(const QString& portuguese);

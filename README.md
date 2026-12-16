# ArtLab

Editor de pixel art e animação para Windows, Linux e Android (Mac no futuro),
feito em C++20 com Qt 6, com dois temas no estilo pixel art dark fantasy:
**Cripta de Pedra** e **Grimório Sangrento**.

- Design: [`docs/superpowers/specs/2026-12-16-artlab-design.md`](docs/superpowers/specs/2026-12-16-artlab-design.md)

## Baixar e instalar

As versões ficam na página **Releases** do repositório.

- **Windows, instalador** — `ArtLab-<versão>-setup-x64.exe`. Instala só para o seu usuário
  (sem pedir administrador), cria o atalho no menu Iniciar e faz os arquivos `.pxa` abrirem no ArtLab.
- **Windows, portátil** — `ArtLab-<versão>-windows-x64.zip`. Descompacte em qualquer pasta e abra
  `ArtLab\artlab.exe`. Não precisa instalar nada (o runtime do Visual C++ já vem junto).
- **Linux** — `ArtLab-<versão>-x86_64.AppImage`. Dê permissão de execução e abra:
  `chmod +x ArtLab-*.AppImage && ./ArtLab-*.AppImage`. Roda em distros com glibc 2.35 ou mais nova
  (Ubuntu 22.04, Debian 12, Fedora 36 em diante).

Para abrir um projeto direto: `artlab caminho/do/projeto.pxa`.

### Android

- **Android 9 ou mais novo** — `ArtLab-<versão>-android-arm64.apk`. No celular, abra a página
  Releases no navegador e toque no `.apk`. Na primeira vez o Android pede para **permitir instalar
  apps desconhecidos** para o navegador (ou para o app de arquivos): permita e toque em Instalar.
- Para atualizar, instale o APK novo por cima: os projetos e as preferências continuam. Isso só
  funciona se os dois APKs foram assinados com a mesma chave; se o Android disser que o pacote
  conflita, desinstale o antigo antes (salve seus `.pxa` fora do app primeiro).
- No celular e no tablet a janela fica no modo **Toque** (dá para trocar em Editar › Preferências ›
  Interface). Dois dedos tocando juntos desfazem, três refazem, pinça amplia; **Arquivo › Compartilhar…**
  manda o PNG, o GIF ou um `.zip` para outro app.

## Compilar

Precisa de CMake 3.25+, Ninja, um compilador C++20 (GCC 11+, MSVC 2022) e Qt 6.8.

```bash
export QT_ROOT=~/Qt/6.8.3/gcc_64      # pasta do Qt
cmake --preset dev && cmake --build --preset dev && ctest --preset dev        # desenvolvimento
cmake --preset release && cmake --build --preset release                      # versão otimizada
```

Pacotes na própria máquina:

- Linux: `packaging/linux/make-appimage.sh build/release dist`
- Windows (no prompt do MSVC, com o Inno Setup 6): `packaging/windows/make-packages.ps1 -BuildDir build/release -OutDir dist`
- Android (Qt 6.8.3 para Android e do desktop, SDK 34, NDK 26.1.10909125, JDK 17):
  `packaging/android/make-apk.sh build/android dist` — as pastas e a chave vêm das variáveis
  explicadas no começo do script; sem a chave, o APK sai assinado com uma chave de depuração.

## Gerar uma versão

1. Suba a versão em `CMakeLists.txt` (`project(ArtLab VERSION x.y.z …)`) e faça o commit no `main`.
2. Crie a tag de um destes jeitos:
   - pelo git: `git tag vx.y.z && git push origin vx.y.z`;
   - pelo site (dá no navegador do celular): **Releases › Draft a new release**, em "Choose a tag"
     digite `vx.y.z` e escolha "Create new tag on publish" (alvo `main`), título `ArtLab x.y.z`,
     e **Publish release**.
3. O workflow **Pacotes** compila, testa, monta os quatro pacotes (o APK é aberto num emulador do
   Android), confere que cada um abre e publica-os na release `vx.y.z` (cria a release se ela ainda não existir). Leva uns 20 minutos. Se a tag não
   bater com a versão do `CMakeLists.txt`, nenhum pacote é publicado.
4. Se essa rodada falhar, dá para refazer sem mexer na tag: **Actions › Pacotes › Run workflow**,
   branch `main`, campo **tag** = `vx.y.z`. Ela monta os pacotes do código da tag e anexa na release.

### Chave de assinatura do Android

Sem chave própria, o workflow assina o APK com uma chave de depuração nova a cada rodada: o APK
instala, mas uma versão nova não atualiza por cima da antiga (é preciso desinstalar antes). Para ter
atualizações por cima, crie a chave uma vez, num computador com JDK:

```bash
keytool -genkeypair -keystore artlab.keystore -alias artlab -keyalg RSA -keysize 4096 \
        -validity 36500 -dname "CN=ArtLab"
base64 -w0 artlab.keystore > artlab.keystore.base64     # no macOS: base64 -i artlab.keystore
```

Depois, no GitHub: **Settings › Secrets and variables › Actions › New repository secret**, crie
`ANDROID_KEYSTORE_BASE64` (o conteúdo de `artlab.keystore.base64`) e `ANDROID_KEYSTORE_PASSWORD`
(a senha que você escolheu no `keytool`). Guarde o `artlab.keystore` e a senha fora do GitHub: sem
eles, as próximas versões não atualizam por cima das que já foram instaladas.

## Mac depois

O código e o CMake já estão prontos para o Mac (`MACOSX_BUNDLE` e o deploy do Qt pelo `cmake --install`).
Para publicar: descomentar a entrada `macOS` em `.github/workflows/package.yml`, gerar um `artlab.icns`,
montar o `.dmg` e assinar/notarizar o app com uma conta de desenvolvedor da Apple.

# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

O `owl-stl` é a biblioteca C++23 própria do usuário para o OwlView, o maestro e apps futuros (um terminal, um editor de texto, uma IDE). **Desde 2026-12-12 este repositório (`JoaoRoch4/owl-stl`, `~/projects/owl-stl`) é a casa da stl** (o usuário: "a stl agora é aqui"): os outros projetos só apontam para este arquivo. O `~/CLAUDE.md` (o ambiente, C/C++ no estilo Google, o build nativo no Termux) vale aqui também.

**Um nome só, `owl`** (desde 2026-12-12, o usuário: "tira esse namespace stl e deixa só o owl", "porque ficou três namespaces redundantes aí, owl-stl também"): o namespace do C++ é `::owl` (antes `::stl`), os headers ficam em `include/owl/` (antes `stl/`), o pacote do CMake é `owl` (`find_package(owl)`, alvos `owl::owl`, `owl::fileinfo`, `owl::term-print`; antes `owl-stl::`), o port do vcpkg é `owl` e as opções e macros são `OWL_*` (antes `OWL_STL_*`). Só o repositório continua `owl-stl`.

## Os dois alvos

- **`owl::owl`**: só headers, sem dependência nenhuma e **sem nada do Qt** (o maestro-build não tem Qt). `owl::HDelegate` (`include/owl/hdelegate.h`): uma chamada guardada por valor em três palavras, **nunca no heap**; existe porque o `std::function` pode alocar, o que as regras dos projetos proíbem. `owl::HTalk` (`htalk.h`): sinais e slots sobre o `HDelegate`, com os slots dentro do próprio `HTalk` (`Capacity`, 8 por padrão; um cheio recusa o próximo), sem threads (partilhe sob uma trava). O membro é `say()` e nada se chama `emit`, `signals` ou `slots`: o header compila ao lado dos do Qt, que os tem como macros.
- **`owl::fileinfo`** (`src/fileinfo/`, biblioteca estática, desligada por padrão: `OWL_FILEINFO`): o que um arquivo contém, lido pelo FFmpeg, pela TagLib e pela Exiv2, para as janelas de informação do OwlView e de outros apps. Quem usa só o `::owl` (o maestro) nunca pode puxar essas bibliotecas.

O comentário do `CMakeLists.txt` cita um `HJni` e um port de overlay no `ports/` do maestro-build: nenhum dos dois existe ainda (2026-12-12).

## Build

Não há presets, testes nem CI neste repositório.

```sh
cmake -S . -B build -G Ninja && cmake --install build --prefix <dir>   # só os headers (conferido 2026-12-12)
cmake -S . -B build -G Ninja -DOWL_FILEINFO=ON -DOWL_FILEINFO_TOOLS=ON && cmake --build build
build/src/fileinfo/owl-fileinfo-dump <arquivo ou URL>...   # uma linha "seção.campo: valor" por campo presente
```

- O `fileinfo` pede o FFmpeg 6.1 ou mais novo pelo **pkg-config** (`libavformat>=60.16`, `libavcodec>=60.31`, `libavutil>=58.29`) e a TagLib e a Exiv2 por `find_package(... CONFIG)`. O Fedora do proot não tem nenhum dos três (o configure para no `pkg_check_modules`); no OwlView eles vêm do vcpkg.
- O FFmpeg vem pelo pkg-config, e só com essas três partes, de propósito: o `FindFFMPEG` do vcpkg linka as dependências de toda parte compilada, e o `avdevice` pede o `camera2ndk`, que só existe no `/system` do Android (o configure falhou no Termux em 2026-12-08). O mesmo pkg-config acha um FFmpeg do sistema.
- `find_package(... GLOBAL)`: as bibliotecas são `PRIVATE`, mas uma biblioteca estática as passa ao link de quem a consome, em outra pasta, onde o alvo importado precisa ser visto.
- Os avisos do `fileinfo` (`PRIVATE`): `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wold-style-cast -Wnon-virtual-dtor -Werror=undef`.
- **A versão** (`project(owl VERSION …)`) é a do pacote, separada da do app: suba-a quando um header mudar, para o binary cache do vcpkg perceber.
- O install (`owl-config.cmake`; os alvos `owl::owl` e, com o `OWL_FILEINFO`, `owl::fileinfo`) só acontece quando este é o projeto de cima (`PROJECT_IS_TOP_LEVEL`), o caso do vcpkg. O `owl-config.cmake` acha de novo as bibliotecas que o `fileinfo` estático linka, com os mesmos nomes (`PkgConfig::owl_libav`, `TagLib::tag`, `Exiv2::exiv2lib`), e as macros `OWL_*` saem exportadas como `0` ou `1` literais (um `$<BOOL:…>` iria para o export sem avaliar).

## Quem usa e onde estão os testes

- **O OwlView recebe a stl pelo vcpkg** (desde 2026-12-12, o usuário: "o pacote também é aqui agora"): o port de overlay `ports/owl` dele baixa um commit daqui (`REF` e `SHA512` no `portfile.cmake`) e instala com a feature `fileinfo`; o `cmake/owlstl.cmake` dele faz `find_package(owl CONFIG REQUIRED)`. **Uma mudança aqui só chega ao app com um commit lá:** o `REF` novo, o `SHA512` do arquivo `https://github.com/JoaoRoch4/owl-stl/archive/<REF>.tar.gz` (`curl -sL … | sha512sum`) e a mesma versão no `vcpkg.json` do port, que é a do `project()` daqui e a do `vcpkg.json` daqui. O port pede o `ffmpeg[avcodec,avformat]`, o `exiv2[xmp]` e a `taglib` sem as features padrão: outra feature mudaria o hash ABI do FFmpeg nos manifestos do OwlView e o recompilaria (horas no celular).
- **Os testes estão no OwlView** (`tests/`: `tst_hdelegate`, `tst_fileinfo*`, `tst_inforeader`, `tst_mediaindex`, `tst_infopage`…) e rodam na nuvem dele (o workflow `Tests`; nunca no celular).
- No OwlView as três bibliotecas são obrigatórias, no app e nos testes (o usuário, 2026-12-08: "no app owlview todas devem estar ligadas"): o `cmake/owlstl.cmake` para o configure se uma estiver desligada, ou se a Exiv2 veio sem BMFF (a feature `bmff` do vcpkg, nos dois manifestos dele), e o adaptador Qt faz `static_assert` nas macros. O adaptador Qt e a janela QML ficam no app (`src/media/info/`, `owl::media::info`), não aqui.
- O maestro-build não usa a stl na `main` dele: só o branch `claude/hdelegate` (worktree `.claude/worktrees/hdelegate`) tem uma cópia do `HDelegate` e do `HTalk` em `src/stl/`.

## `owl::fileinfo` por dentro

Decisões do usuário de 2026-12-08, no desenho da janela de informação única do OwlView (a organização e a sintaxe ele deixou para o Claude: "vc decide"):

- **Uma biblioteca, uma opção e uma macro:** `OWL_FFMPEG`, `OWL_TAGLIB`, `OWL_EXIV2` (ligadas por padrão quando o `fileinfo` está ligado). As macros são **sempre 0 ou 1** (`$<BOOL:…>`) e `PUBLIC`, para quem consome poder fazer `static_assert`; o `-Werror=undef` para o build num `#if OWL_FFMEPG` com erro de digitação. Uma biblioteca desligada devolve `std::nullopt` em tudo o que lê e dá um `WARNING` no configure (desligada por engano, um vídeo pareceria um arquivo sem metadados: "uma verificação e aviso caso não estejam"); ligada e não encontrada, o configure para (`REQUIRED`). `owl::fileinfo::enabledLibraries()` diz com quais o build foi feito, para um log ou uma checagem no início do app.
- **Os tipos das bibliotecas nunca aparecem nos headers públicos** (`include/owl/fileinfo/`): os headers delas ficam `PRIVATE`, `SYSTEM`, e cada uma tem o seu invólucro privado em `src/fileinfo/{ffmpeg,taglib,exiv2}/`. Sem o FFmpeg, o `video/videonone.cpp` entra no lugar do `video/videoprobe.cpp`.
- **Presença** (`present.h`): todo campo é `std::optional`, e uma janela só desenha um campo presente e só abre uma seção com algum campo. Cada leitor converte o "não sei" de cada biblioteca (0, 0/1, `und`, `----`, `n/a`…) em `std::nullopt`, para nenhuma janela mostrar um rótulo vazio, um "N/A" ou um 0 sem sentido; um zero de verdade continua valor.
- **Os leitores:** `readFile(path)` (o sistema de arquivos), `video::probe(location, ProbeOptions)` (o FFmpeg; só o container e os parâmetros, nada é decodificado; um stream `http(s)` desiste em `timeout`, 10 s), `readTags(location)` e `kindOf()` (`classify.h`: o tipo pelo conteúdo, não pela extensão; a Exiv2 primeiro, porque um RAW de câmera não abre no FFmpeg). URLs só o FFmpeg lê (`isUrl()`). Os `Kind` são arquivo, vídeo, áudio e imagem, um nível de namespace por tipo, mas só o vídeo tem modelo (`owl::fileinfo::video`).
- **Os modelos das janelas** (um Template Method): `FileInfoWindowModel` → `MediaInfoWindowModel` → `video::VideoInfoWindowModel`. O modelo decide o que existe e em que ordem (`Show()`, as `Section`, cada `Show*()` só com o campo presente, `HasXxx()`/`ShowXxxIfHave()`); a interface implementa `BeginSection`, `EndSection` e `ShowField` e escreve e formata cada campo (tradução, locale). Assim o mesmo modelo serve uma janela Qt, um terminal ou um editor (`field.h` é o vocabulário entre os dois).
- **As tags** (o usuário: "as tags têm que estar funcionando sempre", porque elas são a base da pesquisa por tags, do índice de tags e de uma janela só de tags, planejados no OwlView): o `readTags()` é **o único leitor**, o mesmo da janela de informação e dessas três. Ele lê exatamente o que o `writeTags()` do OwlView escreve (`src/library/post/tagfile.h`), cada formato no seu lugar: as propriedades da TagLib num MP4 ou Matroska, o XMP da Exiv2 num JPEG, PNG, WebP ou TIFF, a extensão XMP de um GIF (`image/gifxmp.cpp`) e um XMP ao lado (sidecar) nos formatos em que nada escreve dentro. As tags com namespace (`creator`, `series`, `character`, `meta`, `rating`, à moda do Hydrus) também; o `tst_fileinfotags` do OwlView confere a ida e volta. O `kOwlXmpNamespace` tem de ser o mesmo texto do `OWL_XMP_NAMESPACE` do OwlView (`src/core/addresses.h`), o que o mesmo teste confere. O `setUpXmp()` (a `initialize()` da Exiv2 não é thread-safe) roda uma vez antes de ler XMP em várias threads. O `readTags()` nunca lança exceção.

Documentos citados nos comentários que moram no OwlView: o `docs/superpowers/specs/2026-12-08-tags-design.md` (no branch `feat/tags`). O `docs/fileinfo-presence.md` e o `PROMPT_CLAUDE_CODE.md` (o prompt do usuário, em `prompts/owl-info-windows.zip` do OwlView) não estão na `main` dele.

## Convenções

- Todo arquivo começa com `// SPDX-License-Identifier: BSD-3-Clause`, mas o `LICENSE` do repositório é a GPL-3.0: os dois não batem. Pergunte ao usuário antes de mexer em qualquer um.
- Código, comentários e documentação em inglês; comentários de documentação em Javadoc (`/** */`, `/**< */`). Um comentário que cita um pedido do usuário leva a data e as palavras dele em português.
- Namespaces `owl`, `owl::fileinfo`, `owl::fileinfo::video`, `owl::term::print`, `owl::term::print::color`; guards `OWL_<CAMINHO>_H`; os headers públicos incluídos como `"owl/…"`; cada arquivo inclui os headers da std de que precisa (não há PCH).
- Falta o `.clang-format` do estilo Google que o `~/CLAUDE.md` exige em todo projeto C/C++.

# owl::async::process Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Uma biblioteca de processos na owl-stl, `owl::async::process`. Ela abre um programa por `posix_spawn` num grupo de processos próprio, lê o stdout e o stderr linha a linha, espera o fim, mata o grupo inteiro no cancelamento e lê a memória do grupo, com um registro dos processos vivos.

**Architecture:** As funções de texto (separar linhas, ler o `/proc/<pid>/status` e o `/proc/<pid>/stat`) são puras e testadas sozinhas. O `run()` bloqueia a thread que o chama: abre o processo, lê os dois pipes com `poll()` e espera com `waitpid` só no pid dele. O `cancel(id)` funciona de qualquer thread, inclusive antes do início. O registro guarda o id, o nome, o pid e a hora de início de cada processo vivo, sob uma trava. O `processes()` soma a memória de cada grupo na hora em que é chamado.

**Tech Stack:** C++23, POSIX (`posix_spawn`, `pipe2`, `poll`, `waitpid`, `kill`), `/proc`. Só Linux e Android, sem Qt. Entra no `libowl.a` (`owl::owl`).

**Spec:** `docs/superpowers/specs/2026-12-27-priorizar-downloads-design.md` no OwlView (branch `claude/priorizar-downloads`, worktree `~/.cache/wt/OwlView-downloads`), seção "A biblioteca de processos: `owl::async::process`".

## Global Constraints

- Repositório: `~/.cache/wt/owl-stl-process`, branch `claude/owl-async-process`, saído de `origin/main` (`51b93a4`, owl-stl 0.42.0).
- Versão nova: `project(owl VERSION 0.43.0 …)`.
- Abrir só por `posix_spawn`/`posix_spawnp`, nunca `fork`. O Android tem o `posix_spawn` desde a API 28, o `minSdk` do OwlView.
- Nunca `waitpid(-1, …)`, `wait()` nem handler de `SIGCHLD`: o reaper do `java.lang.Process` vive no mesmo processo.
- Pipes por `pipe2(…, O_CLOEXEC)`; o stdin do filho é `/dev/null`.
- Cancelamento: `kill(-pgid, SIGKILL)`. Nunca `SIGTERM`.
- Só Linux e Android: o fonte entra no alvo `owl` só `if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Android)$")`, e o header dá `#error` fora do `__linux__`. A owl-stl também compila no MinGW, que não tem `posix_spawn`.
- Estilo da `owl::async`: nomes em `snake_case`, comentários em inglês e Doxygen `/** */`. `clang-format` estilo Google limpo e `clangd --check` limpo (a regra de C/C++ do `~/CLAUDE.md`).
- Os testes moram no OwlView (`tests/tst_owlprocess.cpp`) e rodam só na nuvem (o workflow `Tests`), nunca no celular.
- Commits em português, com `git -c user.name=Claude -c user.email=noreply@anthropic.com commit …`.

## Review Focus

1. **O yt-dlp escreve o progresso com `\r`, sem `\n`.** O callback recebe cada `\r` como uma linha. Teste: `splitsOnCarriageReturn` (Task 1).
2. **Um cancelamento chega entre o `cancel()` e o pid existir**, ou depois do fim. O processo não abre, ou o `kill` não atinge um pid reciclado. Teste: `cancelBeforeStart` e `cancelAfterEndIsHarmless` (Task 2). Quem chama cancela uma vez só por execução: um cancelamento a mais, guardado, mataria a próxima execução de mesmo id.
3. **O neto (o QuickJS do yt-dlp) morre com o cancelamento** e não segura o pipe aberto, o que travaria o `run()` no `poll`. Teste: `cancelKillsGrandchild` (Task 2).
4. **O nome do processo no `/proc/<pid>/stat` tem espaço ou parêntese.** O grupo é lido depois do último `)`. Teste: `statGroupWithParenthesisInName` (Task 1).
5. **Um processo sai antes de alguém ler a memória dele:** o `/proc/<pid>` some no meio da leitura. O `processes()` não lança exceção, e a memória vem 0. Teste: `processesSurvivesVanishedPid` (Task 3).

---

### Task 1: As funções de texto

**Files:**
- Create: `include/owl/async/process.h` (só as declarações desta task por enquanto)
- Create: `src/async/process.cpp`
- Modify: `CMakeLists.txt` (o `target_sources` condicional da Global Constraints)
- Test: `~/.cache/wt/OwlView-downloads/tests/tst_owlprocess.cpp` (no OwlView)

**Interfaces:**
- Produces, no `namespace owl::async`:
  - `class line_splitter { public: void feed(std::string_view chunk, const std::function<void(std::string_view)>& line); void finish(const std::function<void(std::string_view)>& line); };`
    Uma linha termina em `\n` ou `\r`. Linhas vazias são descartadas, então `\r\n` conta uma vez. O `finish()` entrega o resto sem terminador.
  - `[[nodiscard]] std::int64_t status_memory_bytes(std::string_view proc_status);` dá `(RssAnon + VmSwap) * 1024`, lidos das linhas `RssAnon:` e `VmSwap:` (em kB). Um campo que falta conta 0.
  - `[[nodiscard]] std::optional<int> stat_process_group(std::string_view proc_stat);` dá o 5º campo do `/proc/<pid>/stat` (o `pgrp`), contado depois do último `)`.

- [ ] **Step 1: Escrever o teste que falha** (`tests/tst_owlprocess.cpp`, Qt Test, `class TestOwlProcess : public QObject`, `QTEST_MAIN`, no formato do `tests/tst_owlasync.cpp`)

```cpp
void splitsOnNewline() {
  std::vector<std::string> got;
  owl::async::line_splitter split;
  split.feed("a\nb", [&](std::string_view l) { got.emplace_back(l); });
  split.feed("c\n", [&](std::string_view l) { got.emplace_back(l); });
  split.finish([&](std::string_view l) { got.emplace_back(l); });
  QCOMPARE(got, (std::vector<std::string>{"a", "bc"}));
}
void splitsOnCarriageReturn() {
  std::vector<std::string> got;
  owl::async::line_splitter split;
  split.feed("[download]  10.0%\r[download]  20.0%\r\nend",
             [&](std::string_view l) { got.emplace_back(l); });
  split.finish([&](std::string_view l) { got.emplace_back(l); });
  QCOMPARE(got, (std::vector<std::string>{"[download]  10.0%",
                                          "[download]  20.0%", "end"}));
}
void statusMemory() {
  QCOMPARE(owl::async::status_memory_bytes(
               "Name:\tpython\nRssAnon:\t  180224 kB\nVmSwap:\t    2048 kB\n"),
           std::int64_t{(180224 + 2048) * 1024});
  QCOMPARE(owl::async::status_memory_bytes("Name:\tx\n"), std::int64_t{0});
}
void statGroupWithParenthesisInName() {
  QCOMPARE(owl::async::stat_process_group(
               "4242 (py (thon) x) S 1 4240 4240 0 -1 4194560"),
           std::optional<int>{4240});
  QCOMPARE(owl::async::stat_process_group("garbage"), std::optional<int>{});
}
```

E, em `tests/CMakeLists.txt`, depois de `add_qt_test(owlthread)`: `add_qt_test(owlprocess)`.

- [ ] **Step 2: Implementar os três** em `include/owl/async/process.h` e `src/async/process.cpp`, com as assinaturas acima. O header começa com `#if !defined(__linux__)` e `#error "owl::async::process needs Linux or Android"`.

- [ ] **Step 3: Compilar a owl-stl no Termux nativo**

Run: `cd ~/.cache/wt/owl-stl-process && native python3 build.py --only core`
Expected: termina com código 0, e o `libs/core-release/libowl.a` tem `process.o` (`llvm-ar t libs/core-release/libowl.a | grep process`).

- [ ] **Step 4: Commit** (owl-stl: `include/owl/async/process.h`, `src/async/process.cpp`, `CMakeLists.txt`; OwlView, no branch dele: `tests/tst_owlprocess.cpp`, `tests/CMakeLists.txt`)

Mensagem na owl-stl: `owl::async::process: as linhas, a memória e o grupo lidos do texto`.

### Task 2: Abrir, esperar e cancelar

**Files:**
- Modify: `include/owl/async/process.h`, `src/async/process.cpp`
- Test: `tests/tst_owlprocess.cpp` (OwlView)

**Interfaces:**
- Consumes: `line_splitter` (Task 1).
- Produces, no `namespace owl::async`:
  - `enum class stream { out, err };`
  - `struct process_spec { std::string id; std::string name; std::string program; std::vector<std::string> args; std::vector<std::string> env; bool clear_env = false; bool merge_err = false; };`
    - `id`: o do `cancel()`; pode ser vazio, e aí não é cancelável;
    - `name`: o do registro (`"yt-dlp"`, `"gallery-dl"`);
    - `program`: com `/` vai para o `posix_spawn`, sem `/` vai para o `posix_spawnp`;
    - `env`: entradas `"NOME=valor"` aplicadas por cima do `environ` do processo, e cada uma substitui a variável de mesmo nome. É o que o `ProcessBuilder.environment()` do Java faz: o Python precisa do `ANDROID_ROOT`, do `ANDROID_DATA` e das raízes das APEX que o app já tem;
    - `clear_env`: começa sem nenhuma variável, só com as `env`;
    - `merge_err`: o stderr vai para o pipe do stdout.
  - `struct process_result { int exit_code = -1; int signal = 0; bool cancelled = false; std::string out; std::string err; std::string spawn_error; };`
    - `exit_code` vale -1 quando o processo não abriu ou um sinal o encerrou;
    - `signal`: o `WTERMSIG`, ou 0;
    - `spawn_error`: o `strerror` do `posix_spawn`, vazio quando abriu.
  - `using line_handler = std::function<void(stream, std::string_view line)>;`
  - `process_result run_process(const process_spec& spec, const line_handler& lines = {});`
    Bloqueia até o fim. As linhas chegam na thread que chamou.
  - `void cancel_process(const std::string& id);`
    Funciona de qualquer thread. Com o processo vivo, faz `kill(-pgid, SIGKILL)`. Sem um processo vivo com esse id, guarda o id, e o próximo `run_process` com ele não abre: volta `cancelled = true` sem processo.

**Decisões que o teste não fixa:**
- **Atributos do `posix_spawnattr`:**
  - `POSIX_SPAWN_SETPGROUP` com `pgroup` 0;
  - `POSIX_SPAWN_SETSIGMASK` com a máscara vazia (a thread da ART bloqueia sinais, e o filho herdaria a máscara);
  - `POSIX_SPAWN_SETSIGDEF` com todos os sinais, menos `SIGKILL` e `SIGSTOP`.
- **File actions:** `adddup2` do `/dev/null` (aberto com `O_CLOEXEC`) para o 0, do lado de escrita do pipe de saída para o 1, e do pipe de erro (ou do de saída, com o `merge_err`) para o 2.
- **A espera:**
  - o laço chama `poll()` nos dois pipes com timeout de 1000 ms. A cada volta: `owl::async::heartbeat()`, e se `owl::async::asked_to_die()`, mata o grupo como no `cancel_process`;
  - quando os dois pipes chegam ao fim, o `run_process` chama `waitpid(pid, &status, 0)`, repetido em `EINTR`;
  - **ordem com a trava:** o pid entra no registro dos vivos sob a trava logo depois do `posix_spawn`. Sai dele sob a mesma trava, antes do `waitpid`, depois do fim dos pipes. Assim, um `cancel_process` atrasado nunca mata um pgid reciclado. O `kill` do cancelamento roda sob a trava.
- **O ambiente:** monte o `envp` copiando o `environ` (sem as chaves que as `env` sobrescrevem) e acrescentando as `env`; com o `clear_env`, só as `env`. A cópia do `environ` é feita na hora do `run_process`.
- **O resultado:** `out` e `err` guardam o texto inteiro, as linhas de cada um sem o terminador, unidas por `\n`. Com o `merge_err`, o `err` fica vazio.

- [ ] **Step 1: Escrever os testes que falham** (no `tst_owlprocess.cpp`; `sh` e `sleep` do sistema)

```cpp
void runsAndSplitsStreams() {
  std::vector<std::pair<owl::async::stream, std::string>> got;
  const auto r = owl::async::run_process(
      {.name = "sh", .program = "sh",
       .args = {"-c", "echo out1; echo err1 >&2; printf 'p\\rq\\n'; exit 3"}},
      [&](owl::async::stream s, std::string_view l) { got.emplace_back(s, l); });
  QCOMPARE(r.exit_code, 3);
  QCOMPARE(r.out, std::string("out1\np\nq"));
  QCOMPARE(r.err, std::string("err1"));
  QVERIFY(std::ranges::count(got, std::pair{owl::async::stream::err, std::string("err1")}) == 1);
}
void mergesErr() {
  const auto r = owl::async::run_process(
      {.name = "sh", .program = "sh", .args = {"-c", "echo a; echo b >&2"}, .merge_err = true});
  QCOMPARE(r.out, std::string("a\nb"));
  QVERIFY(r.err.empty());
}
void inheritsAndOverrides() {
  qputenv("OWL_KEPT", "kept");
  qputenv("OWL_X", "old");
  const auto r = owl::async::run_process(
      {.name = "sh", .program = "/bin/sh", .args = {"-c", "echo \"$OWL_KEPT $OWL_X\""},
       .env = {"OWL_X=42"}});
  QCOMPARE(r.out, std::string("kept 42"));
  const auto clear = owl::async::run_process(
      {.name = "sh", .program = "/bin/sh", .args = {"-c", "echo \"[$OWL_KEPT]\""},
       .env = {"PATH=/usr/bin:/bin"}, .clear_env = true});
  QCOMPARE(clear.out, std::string("[]"));
}
void spawnErrorIsReported() {
  const auto r = owl::async::run_process({.name = "x", .program = "/nonexistent/owl-x"});
  QVERIFY(!r.spawn_error.empty() || r.exit_code == 127);
}
void cancelKillsGrandchild() {
  // sh opens sleep, which inherits stdout: unless the whole group dies, the
  // pipe stays open and run_process never returns.
  QElapsedTimer took; took.start();
  auto future = std::async(std::launch::async, [] {
    return owl::async::run_process(
        {.id = "t1", .name = "sh", .program = "sh", .args = {"-c", "sleep 30 & sleep 30"}});
  });
  QTest::qWait(300);
  owl::async::cancel_process("t1");
  const auto r = future.get();
  QVERIFY(r.cancelled);
  QCOMPARE(r.signal, SIGKILL);
  QVERIFY(took.elapsed() < 5000);
}
void cancelBeforeStart() {
  owl::async::cancel_process("t2");
  const auto r = owl::async::run_process(
      {.id = "t2", .name = "sh", .program = "sh", .args = {"-c", "echo ran"}});
  QVERIFY(r.cancelled);
  QVERIFY(r.out.empty());
}
void cancelAfterEndIsHarmless() {
  QCOMPARE(owl::async::run_process({.id = "t3", .name = "sh", .program = "sh",
                                     .args = {"-c", "exit 0"}}).exit_code, 0);
  owl::async::cancel_process("t3");  // Remembered for a next run "t3".
  QVERIFY(owl::async::run_process({.id = "t3", .name = "sh", .program = "sh",
                                    .args = {"-c", "exit 0"}}).cancelled);
}
```

- [ ] **Step 2: Implementar `run_process` e `cancel_process`** em `src/async/process.cpp`, com as decisões acima.

- [ ] **Step 3: Compilar** `native python3 build.py --only core`. Esperado: código 0.

- [ ] **Step 4: Commit** (os dois repositórios). Na owl-stl: `owl::async::process: abrir num grupo, ler, esperar e cancelar`.
- [ ] **Step 5: O primeiro teste na nuvem.** Pergunte antes ao usuário.
  - Faça o push do `claude/owl-async-process`. No OwlView, aponte o `OWL_STL_COMMIT` para a ponta dele e o `OWL_STL_VERSION` para 0.43.0, e faça o push do `claude/priorizar-downloads`.
  - Rode `gh workflow run tests.yml --ref claude/priorizar-downloads`.
  - Esperado: o `tst_owlprocess` das Tasks 1 e 2 passa.
  - A partir daqui, cada task repete o push dos dois e a execução, em vez de esperar a Task 4.

### Task 3: O registro e a memória do grupo

**Files:**
- Modify: `include/owl/async/process.h`, `src/async/process.cpp`
- Test: `tests/tst_owlprocess.cpp` (OwlView)

**Interfaces:**
- Consumes: `stat_process_group`, `status_memory_bytes` (Task 1), o registro dos vivos (Task 2).
- Produces:
  - `struct process_info { std::string id; std::string name; int pid = 0; std::chrono::milliseconds alive{0}; std::int64_t memory_bytes = 0; };`
  - `[[nodiscard]] std::vector<process_info> processes();`
    Os processos vivos que o `run_process` abriu. A memória é a soma de `status_memory_bytes` de todo `/proc/<n>/status` cujo `stat_process_group` é o pgid do processo, lidos na chamada. A trava não fica presa durante a leitura do `/proc`: a lista é copiada sob ela, e o `/proc` é lido depois.

- [ ] **Step 1: Escrever os testes que falham**

```cpp
void listsWhileAlive() {
  auto future = std::async(std::launch::async, [] {
    return owl::async::run_process({.id = "t4", .name = "gallery-dl", .program = "sh",
                                    .args = {"-c", "sleep 30 & sleep 30"}});
  });
  QTRY_VERIFY(std::ranges::any_of(owl::async::processes(),
                                  [](const auto& p) { return p.id == "t4"; }));
  const auto mine = *std::ranges::find_if(owl::async::processes(),
                                          [](const auto& p) { return p.id == "t4"; });
  QCOMPARE(mine.name, std::string("gallery-dl"));
  QVERIFY(mine.pid > 0);
  QVERIFY(mine.memory_bytes > 0);
  owl::async::cancel_process("t4");
  future.get();
  QVERIFY(std::ranges::none_of(owl::async::processes(),
                               [](const auto& p) { return p.id == "t4"; }));
}
void processesSurvivesVanishedPid() {
  for (int i = 0; i < 50; ++i) {
    auto f = std::async(std::launch::async, [] {
      return owl::async::run_process({.name = "sh", .program = "sh", .args = {"-c", "exit 0"}});
    });
    (void)owl::async::processes();  // Must not throw while pids come and go.
    f.get();
  }
}
```

- [ ] **Step 2: Implementar `processes()`.**

- [ ] **Step 3: Compilar** `native python3 build.py --only core`. Esperado: código 0.

- [ ] **Step 4: Commit.** Na owl-stl: `owl::async::process: o registro e a memória do grupo`.

### Task 4: Versão, documentação, binários e o teste na nuvem

**Files:**
- Modify: `CMakeLists.txt` (`project(owl VERSION 0.43.0 …)`), `src/async/headers.cpp` (`#include "owl/async/process.h"  // IWYU pragma: keep`, dentro de `#if defined(__linux__)`), `CLAUDE.md` (um item `owl::async::process` depois do de `owl::async::thread<T>`: o que é, o pedido do usuário com a data, "a e b em owl::async::process", e as decisões da Global Constraints)
- Modify (OwlView, branch `claude/priorizar-downloads`): `cmake/owl.cmake` (`OWL_STL_COMMIT` = o commit da ponta do `claude/owl-async-process` já no GitHub, `OWL_STL_VERSION 0.43.0`)

- [ ] **Step 1: Formato e clangd.**
  - Rode `git ls-files -co --exclude-standard '*.cpp' '*.h' | xargs clang-format --dry-run --Werror`. Esperado: nenhuma saída.
  - Rode `clangd --check=src/async/process.cpp --check-locations=false` e o mesmo para o header, com o banco de compilação do `build.py`. Esperado: nenhum diagnóstico.
- [ ] **Step 2: Os binários das libs.**
  - Rode `native python3 build.py --only core` e depois `native python3 build.py --android --only core`.
  - Esperado: os dois com código 0. O `libowl.a` do Android em `libs/core-android-release/` (o nome que o `build.py --list` mostra) tem `process.o`.
- [ ] **Step 3: Commit** na owl-stl: `0.43.0: owl::async::process, os processos num grupo, com a memória deles`.
- [ ] **Step 4: Push e PR em rascunho da owl-stl.** Pergunte ao usuário antes, porque a owl-stl não tem regra de push escrita.
  - Comando: `git push -u origin claude/owl-async-process`, e depois `gh pr create --draft`, com o corpo terminando na atribuição da sessão.
  - Esperado: o workflow `Build` da owl-stl fica verde no PR.
- [ ] **Step 5: O teste na nuvem do OwlView.**
  - No branch do OwlView, troque o `OWL_STL_COMMIT` para o commit do Step 3 e o `OWL_STL_VERSION` para 0.43.0. Commit: `owl-stl 0.43.0 (branch): o teste do owl::async::process`.
  - Push do `claude/priorizar-downloads` (pergunte antes, pela regra do OwlView), e depois `gh workflow run tests.yml --ref claude/priorizar-downloads`.
  - Esperado: o `tst_owlprocess` passa, e os outros testes também. Um teste quebrado pelos 0.35 a 0.42 da owl-stl é consertado aqui, antes do resto.
- [ ] **Step 6: O merge da owl-stl é do usuário.** Depois dele, o plano do OwlView (`docs/superpowers/plans/2026-12-27-priorizar-downloads.md`) começa fixando o commit do merge.

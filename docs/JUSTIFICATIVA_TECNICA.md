# Justificativa Técnica e Aprofundamento do Ambiente — CarLink OBD-BT

Este documento fundamenta as decisões técnicas de engenharia de software tomadas na preparação do repositório **CarLink OBD-BT** (linguagem **C11**), cujo objetivo é processar dados de diagnóstico veicular (**OBD-II / CAN-Bus**) obtidos pelo conector ligado ao cabo do carro e enviá-los via **Bluetooth** para uma **multimídia Android automotiva**.

---

## 1. Por que Linguagem C (C11) neste Domínio?

1. **Proximidade com Hardware Embarcado (Conector OBD-II/CAN)**: O adaptador conectado à porta OBD-II do carro opera tipicamente em microcontroladores (ESP32, STM32, NXP) ou Linux embarcado com restrições rígidas de RAM/Flash e latência determinística. C11 não possui *Garbage Collector*, evitando pausas imprevisíveis na leitura do barramento CAN.
2. **Reuso Direto na Multimídia Android via NDK/JNI**: O mesmo núcleo C (`carlink_core`) que roda no conector pode ser compilado como biblioteca compartilhada (`libcarlink_jni.so`) para `arm64-v8a` no Android NDK, garantindo que o parser de PIDs, validação de CRC-16 e regras de alerta sejam idênticos nas duas pontas.
3. **Escolha explícita de C11 (`CMAKE_C_EXTENSIONS OFF`)**: C11 traz `<stdint.h>`, `<stdbool.h>`, alinhamento portável e melhor suporte em analisadores estáticos modernos do que C89/C90, sem depender de extensões proprietárias GNU/MSVC.

---

## 2. Gerenciador de Dependências: `vcpkg` (Manifest Mode) + `CMakePresets.json`

### Dependências Gerenciadas ([`vcpkg.json`](../vcpkg.json))
- **`cjson`**: Parser/serializador JSON leve em ANSI C para estruturar os pacotes enviados via Bluetooth para a multimídia Android.
- **`zlib`**: Suporte a compressão de logs históricos de falhas (DTCs).
- **`cmocka`** (feature `tests`): Framework de testes unitários em C puro (sem exigir C++), com suporte nativo a *mocking* de callbacks de hardware (como o envio Bluetooth).

### Outras Opções Disponíveis e Comparativo Técnico

| Opção | Pontos Fortes | Limitações no Nosso Cenário | Veredito |
| :--- | :--- | :--- | :--- |
| **vcpkg (Manifest Mode)** | Manifesto declarativo em JSON (`vcpkg.json`), integração nativa com CMake (`CMAKE_TOOLCHAIN_FILE`), cache binário e *triplets* prontos para **Android NDK** (`arm64-android`) sem exigir Python no manifesto. | Primeira compilação de pacotes pode levar alguns minutos sem cache binário. | **Escolhido (Primário)** |
| **Conan 2 (`conanfile.py`)** | Excelente versionamento e *lockfiles* granulares (`conan.lock`), muito forte em grandes monorepos C/C++. | É escrito em Python e usa `conanfile.py` para receitas avançadas; como a proposta exige ecossistema fora do Python, manter tudo em JSON + CMake ficou mais coeso. | Alternativa sólida |
| **CMake `FetchContent`** | Zero ferramentas externas além do CMake e Git. | Baixa e recompila dependências por diretório `build/`, não possui cache binário global nem resolução transitiva de conflitos de versão. | **Usado apenas como Fallback** (`CARLINK_USE_FETCHCONTENT=ON`) |
| **Git Submodules** | Simples para projetos pequenos com 1–2 bibliotecas *header-only*. | Polui o histórico do Git, dificulta atualização de versões e não resolve flags de cross-compilation Android automaticamente. | Descartado |
| **pkg-config / Sistema (`apt`)** | Rápido no Linux nativo. | Não é portável para Windows nem para cross-compilation Android NDK (`arm64-v8a`). | Apenas para CI Linux rápido |

---

## 3. Formatador e Organizador de `#include`s: `clang-format`

Em C, a organização de "imports" equivale à ordenação e agrupamento das diretivas `#include`. A ordem errada de `#include`s em C frequentemente mascara dependências ocultas dentro de arquivos `.h`.

### Configuração Adotada ([`.clang-format`](../.clang-format))
- **`BasedOnStyle: LLVM`** com `IndentWidth: 4`, `ColumnLimit: 100`, `PointerAlignment: Right` (`char *ptr`), `BreakBeforeBraces: Attach`.
- **`SortIncludes: CaseSensitive`** + **`IncludeBlocks: Regroup`** + **`IncludeCategories`**:
  1. **Prioridade 0 (`IncludeIsMainRegex`)**: Header correspondente ao próprio arquivo `.c` (ex.: `obd_protocol.h` no topo de `obd_protocol.c`). *Motivo técnico*: garante que todo `.h` seja autocontido e compile isoladamente.
  2. **Prioridade 1**: Headers internos do projeto (`"carlink/..."`).
  3. **Prioridade 2**: Outros headers locais entre aspas.
  4. **Prioridade 3**: Bibliotecas de terceiros (`<cjson/...>`, `<zlib.h>`).
  5. **Prioridade 4**: Headers de plataforma/sistema (`<jni.h>`, `<android/log.h>`, `<termios.h>`).
  6. **Prioridade 5**: Biblioteca padrão C (`<stdbool.h>`, `<stdint.h>`, `<stdio.h>`, `<string.h>`).
- **Caso especial documentado (`cmocka.h`)**: Em [`tests/test_obd_bt.c`](../tests/test_obd_bt.c), o `<cmocka.h>` exige tecnicamente que `<setjmp.h>`, `<stdarg.h>` e `<stddef.h>` sejam incluídos *antes* dele. Por isso, aplicamos `/* clang-format off */` especificamente nesse bloco de inclusão com comentário explicativo.

### Outras Opções Disponíveis
- **GNU `indent`**: Ferramenta clássica, porém antiga; tem suporte limitado a construções modernas de C11 e **não organiza/agrupa `#include`s**.
- **Artistic Style (`astyle`)**: Rápido e simples, mas **não ordena `#include`s**.
- **`uncrustify`**: Extremamente configurável (suporta categorias de `#include`), porém possui configuração muito verbosa (~700 opções) e menor integração nativa com IDEs (VS Code, CLion, clangd) do que `clang-format`.
- **`include-what-you-use` (IWYU)**: Complementar (detecta `#include`s não utilizados ou faltantes), mas não formata código nem substitui o `clang-format`.

---

## 4. Linter e Checagem Estática de Código: `clang-tidy` + `Cppcheck` + Flags + Sanitizers

Em software automotivo e embarcado em C, bugs de memória (*buffer overflow*, ponteiro nulo, conversão implícita com perda de sinal, vazamento de `cJSON`) podem travar a telemetria ou gerar leituras falsas no painel do motorista. Adotamos uma estratégia **em múltiplas camadas**:

### Camada 1: Compilador Rigoroso ([`CMakeLists.txt`](../CMakeLists.txt))
Flags ativas em todos os alvos: `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef` (e `-fanalyzer` no GCC 10+).
- *Motivo técnico*: `-Wconversion` e `-Wsign-conversion` capturam erros comuns em decodificação OBD-II/CAN onde bytes `uint8_t` são convertidos para temperaturas com sinal (`int16_t`).

### Camada 2: `Cppcheck` ([`.cppcheck-suppressions`](../.cppcheck-suppressions))
Analisador estático leve focado em C/C++ com `--std=c11 --enable=warning,style,performance,portability`.
- *Motivo técnico*: Diferente do `clang-tidy`, o `cppcheck` não exige `compile_commands.json` pré-gerado, permitindo rodar rapidamente dentro do `pre-commit` mesmo antes do primeiro build, além de oferecer suporte futuro a regras **MISRA C:2012** (`--addon=misra`).

### Camada 3: `clang-tidy` ([`.clang-tidy`](../.clang-tidy))
Análise baseada na **AST real do compilador** (via `CMAKE_EXPORT_COMPILE_COMMANDS=ON`), habilitando:
- **`cert-*`**: Regras do padrão **SEI CERT C Coding Standard** (segurança em C).
- **`bugprone-*` e `clang-analyzer-*`**: Detecção de *use-after-free*, divisão por zero, dereferência de `NULL` e vazamentos de memória.
- **`readability-identifier-naming`**: Impõe `snake_case` para funções/variáveis/structs, `UPPER_CASE` para macros/enums e sufixo `_t` para `typedef`.

### Camada 4: Sanitizers em CI (`AddressSanitizer` + `UBSan`)
No preset `ci-asan`, compilamos com `-fsanitize=address,undefined` para capturar *undefined behavior* e corrupções de heap durante a execução do `CTest`.

### Outras Opções Disponíveis
- **`splint`**: Baseado em C90; falha ou gera falsos positivos com headers C11 (`<stdint.h>`, `<stdbool.h>`).
- **`flawfinder`**: Faz apenas busca lexical (*regex*) por nomes de funções; não entende fluxo de dados nem AST.
- **Coverity / PC-lint Plus / SonarQube**: Muito poderosos (inclusive para certificação ISO 26262 / MISRA), porém proprietários ou pesados para setup local de desenvolvimento em trio.

---

## 5. Proteção para Commits: `.githooks/` + `Lefthook` + GitHub Actions CI

### Estratégia Escolhida
1. **Hooks Nativos Versionados ([`.githooks/`](../.githooks/))** ativados via `git config core.hooksPath .githooks` (automaticamente pelo CMake ou via `scripts/setup-hooks.*`):
   - **[`pre-commit`](../.githooks/pre-commit)**:
     1. Bloqueia commits diretos em `main`/`master` (forçando fluxo via *feature branch* + Pull Request).
     2. Bloqueia arquivos maiores que 512 KB (evita binários/dumps no Git) e padrões de chaves privadas/tokens.
     3. Bloqueia funções C inseguras banidas (`gets`, `strcpy`, `strcat`, `sprintf`, `vsprintf`), exigindo alternativas com limite de buffer (`snprintf`, `memcpy` validado).
     4. Executa `clang-format --dry-run --Werror` nos arquivos `.c`/`.h` em *stage*.
     5. Executa `cppcheck` (e `clang-tidy` se `compile_commands.json` existir).
   - **[`commit-msg`](../.githooks/commit-msg)**:
     - Impõe **Conventional Commits** (`feat(obd): ...`, `fix(bt): ...`, `build(cmake): ...`), mantendo histórico legível e automatizável para *changelogs*.
   - **[`pre-push`](../.githooks/pre-push)**:
     - Executa a suíte de testes unitários (`ctest`) antes de enviar commits ao repositório remoto.
2. **Orquestrador Paralelo Alternativo ([`lefthook.yml`](../lefthook.yml))**:
   - Escrito em **Go** (binário único, sem Python e sem Node.js), capaz de executar todas as validações em paralelo.
3. **Proteção Server-Side ([`.github/workflows/ci.yml`](../.github/workflows/ci.yml))**:
   - *Motivo técnico fundamental*: Todo hook local pode ser contornado com `git commit --no-verify`. Portanto, o GitHub Actions valida novamente formatação, análise estática, testes com ASan/UBSan e *cross-compilation* Android NDK (`arm64-v8a`) antes de permitir o *merge*.

### Outras Opções Disponíveis
- **`pre-commit` (framework em Python)**: Muito popular, porém depende de runtime Python e *virtualenvs* para rodar os hooks — contrariando a proposta de manter o ambiente desacoplado de Python.
- **`husky` + `commitlint`**: Padrão no ecossistema JavaScript/Node.js; introduziria `package.json` e `node_modules` desnecessariamente em um projeto C embarcado.
- **`.git/hooks/` padrão sem versionamento**: A pasta `.git/hooks` não é rastreada pelo Git; cada membro do trio teria que copiar scripts manualmente. Usar `core.hooksPath .githooks` resolve isso nativamente.

---

## 6. Roteiro Sugerido de Apresentação para o Trio

1. **Integrante 1 — Contexto do Projeto + Dependências (`vcpkg` / `CMake`)**:
   - Explica o fluxo carro (OBD-II) → conector em C11 → Bluetooth (CRC-16 + JSON) → Multimídia Android (JNI).
   - Mostra `vcpkg.json`, `CMakePresets.json` (incluindo o preset `android-arm64`) e o motivo da escolha frente a Conan 2 e `FetchContent`.
2. **Integrante 2 — Formatação (`clang-format`) + Análise Estática (`clang-tidy` / `cppcheck`)**:
   - Demonstra `scripts/format.sh --check` (ou `.ps1`), explica a ordem de `#include`s e a exceção documentada do `cmocka.h`.
   - Mostra `.clang-tidy` (CERT-C, `bugprone-*`, `snake_case`) e flags `-Wconversion` / `-fsanitize=address,undefined`.
3. **Integrante 3 — Proteção de Commits (`.githooks/`, `lefthook.yml` e CI)**:
   - Demonstra na prática o hook bloqueando:
     1. Um commit direto na `main` ou mensagem fora do Conventional Commits.
     2. Uma chamada insegura como `strcpy(...)` ou código desformatado.
   - Explica por que não foi usado `pre-commit` (Python) ou `husky` (Node.js) e como o GitHub Actions fecha a brecha do `--no-verify`.

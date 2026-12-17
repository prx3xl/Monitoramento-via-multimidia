# Entrega — Avaliação: Preparação de Ambiente de Desenvolvimento

Repositório em **C (C11)** com os 4 itens pedidos configurados. Cada item traz a ferramenta escolhida, onde está configurada, as alternativas avaliadas e o motivo técnico da escolha.

> Detalhamento completo: [`docs/JUSTIFICATIVA_TECNICA.md`](docs/JUSTIFICATIVA_TECNICA.md)

## Resumo

| Item pedido | Ferramenta escolhida | Onde está configurado |
| :--- | :--- | :--- |
| Gerenciador de dependências | **vcpkg** + CMake Presets | [`vcpkg.json`](vcpkg.json), [`CMakeLists.txt`](CMakeLists.txt), [`CMakePresets.json`](CMakePresets.json) |
| Formatador e organizador de imports | **clang-format** | [`.clang-format`](.clang-format), [`scripts/format.sh`](scripts/format.sh) |
| Linter | **clang-tidy** + **Cppcheck** + flags do compilador | [`.clang-tidy`](.clang-tidy), [`.cppcheck-suppressions`](.cppcheck-suppressions), [`scripts/lint.sh`](scripts/lint.sh) |
| Proteção para commits | **Git hooks** + Lefthook + GitHub Actions | [`.githooks/`](.githooks/), [`lefthook.yml`](lefthook.yml), [`.github/workflows/ci.yml`](.github/workflows/ci.yml) |

---

## 1. Gerenciador de dependências — vcpkg

**O que faz:** instala as bibliotecas declaradas no `vcpkg.json`: `cjson` (JSON enviado por Bluetooth), `zlib` (compressão de logs) e `cmocka` (testes). O `CMakePresets.json` padroniza o build (`dev-linux`, `dev-windows`, `ci-asan`, `android-arm64`).

**Por que vcpkg:** manifesto em JSON, integração nativa com CMake, cache binário e suporte pronto a Android NDK.

| Alternativa | Por que não |
| :--- | :--- |
| Conan 2 | Escrito em Python (`conanfile.py`); a proposta pede fugir do Python |
| CMake FetchContent | Sem cache binário; recompila por pasta (ficou como fallback) |
| Git submodules | Poluem o histórico e dificultam atualizar versões |
| pkg-config / apt | Não funciona em Windows nem Android |

## 2. Formatador e organizador de imports — clang-format

**O que faz:** padroniza o estilo (base LLVM, indentação 4, 100 colunas) e **ordena e agrupa os `#include`**: header do próprio arquivo → headers do projeto → terceiros → plataforma → biblioteca padrão.

**Por que essa ordem:** o header do próprio arquivo primeiro garante que todo `.h` compile sozinho.

| Alternativa | Por que não |
| :--- | :--- |
| GNU indent | Antigo e não organiza `#include` |
| astyle | Não ordena `#include` |
| uncrustify | ~700 opções, configuração verbosa |
| include-what-you-use | Só aponta includes sobrando/faltando; não formata |

**Como rodar:** `./scripts/format.sh --check`

## 3. Linter — clang-tidy + Cppcheck

**O que faz:** análise estática em camadas:
- **flags do compilador** (`-Wall -Wextra -Wconversion`): conversões perigosas de tipo;
- **Cppcheck**: rápido, roda sem compilar antes;
- **clang-tidy** (`cert-*`, `bugprone-*`): ponteiro nulo, vazamento de memória, nomes em `snake_case`;
- **ASan/UBSan** no CI: erros de memória durante os testes.

| Alternativa | Por que não |
| :--- | :--- |
| splint | Baseado em C90; falha com C11 |
| flawfinder | Só busca texto; não entende o código |
| Coverity / SonarQube | Proprietários ou pesados |

**Como rodar:** `./scripts/lint.sh`

## 4. Proteção para commits — Git hooks + Lefthook + CI

**O que faz:** hooks versionados em `.githooks/`, ativados com `./scripts/setup-hooks.sh`:
- `pre-commit`: bloqueia commit na `main`, arquivos > 512 KB, tokens/chaves, funções inseguras (`strcpy`, `gets`...) e código mal formatado;
- `commit-msg`: exige Conventional Commits (ex.: `feat(obd): ler rpm`);
- `pre-push`: roda os testes antes do push.

O **GitHub Actions** refaz todas as checagens no servidor, porque hooks locais podem ser pulados com `--no-verify`. O `lefthook.yml` é uma alternativa em Go que roda tudo em paralelo.

| Alternativa | Por que não |
| :--- | :--- |
| pre-commit (framework) | Depende de Python |
| husky | Depende de Node.js |
| `.git/hooks` padrão | Não é versionado; cada um teria que copiar |

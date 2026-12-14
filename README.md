# CarLink OBD-BT (`carlink-obd-bt`)

Motor em **linguagem C (C11)** para coleta de telemetria veicular via **conector OBD-II / CAN-Bus** ligado ao cabo de diagnóstico do carro e transmissão via **Bluetooth (RFCOMM/SPP ou BLE)** para **multimídias Android automotivas** (via ponte nativa Android NDK/JNI).

---

## Arquitetura do Sistema

```text
+-------------------+      OBD-II / CAN      +---------------------------+
|  ECU do Veiculo   | ---------------------> |  Conector no Cabo do Carro |
| (RPM, Temp, Volt) |   ISO 15765-4 / J1979  |  (Firmware / Bridge C11)   |
+-------------------+                        +-------------+-------------+
                                                           |
                                              Bluetooth SPP / BLE
                                              (Frame STX + CRC16 + JSON)
                                                           |
                                                           v
                                             +---------------------------+
                                             |   Multimidia Android      |
                                             | App Kotlin <-> libcarlink |
                                             |       _jni.so (NDK)       |
                                             +---------------------------+
```

---

## Os 4 Pilares de Engenharia Configurados

| Pilar | Ferramenta Escolhida | Arquivos de Configuração | Alternativas Avaliadas |
| :--- | :--- | :--- | :--- |
| **Gerenciador de Dependências** | **vcpkg (Manifest Mode)** + **CMake Presets** (+ fallback `FetchContent`) | [`vcpkg.json`](vcpkg.json), [`CMakeLists.txt`](CMakeLists.txt), [`CMakePresets.json`](CMakePresets.json) | Conan 2, Meson WrapDB, Git Submodules, pkg-config |
| **Formatador & `#include`s** | **clang-format** (LLVM) com `SortIncludes` + `IncludeCategories` | [`.clang-format`](.clang-format), [`.clang-format-ignore`](.clang-format-ignore), [`scripts/format.sh`](scripts/format.sh), [`scripts/format.ps1`](scripts/format.ps1) | GNU `indent`, `uncrustify`, `astyle`, `IWYU` |
| **Linter / Análise Estática** | **clang-tidy** (CERT-C/Bugprone) + **Cppcheck** + flags `-Wall -Wextra -Wconversion` + ASan/UBSan | [`.clang-tidy`](.clang-tidy), [`.cppcheck-suppressions`](.cppcheck-suppressions), [`scripts/lint.sh`](scripts/lint.sh), [`scripts/lint.ps1`](scripts/lint.ps1) | `splint`, `flawfinder`, PC-lint Plus, Coverity |
| **Proteção para Commits** | **Git Hooks nativos** (`.githooks/` via `core.hooksPath`) + **Lefthook** + **GitHub Actions CI** | [`.githooks/`](.githooks/), [`lefthook.yml`](lefthook.yml), [`.github/workflows/ci.yml`](.github/workflows/ci.yml) | `pre-commit` (Python), `husky` (Node.js) |

> Para a análise comparativa detalhada, motivos técnicos e roteiro de apresentação em trio, leia:
> **[`docs/JUSTIFICATIVA_TECNICA.md`](docs/JUSTIFICATIVA_TECNICA.md)**.

---

## Estrutura do Repositório

```text
.
├── .github/workflows/ci.yml       # Protecao server-side (CI + ASan + NDK)
├── .githooks/                     # Protecao local versionada (pre-commit, commit-msg, pre-push)
├── docs/
│   └── JUSTIFICATIVA_TECNICA.md   # Comparativo tecnico e roteiro de apresentacao
├── include/carlink/
│   ├── bt_transport.h             # Enquadramento Bluetooth, CRC-16-CCITT e JSON
│   ├── jni_bridge.h               # Contrato nativo Android NDK/JNI
│   ├── obd_protocol.h             # Decodificador de PIDs OBD-II (SAE J1979)
│   └── vehicle_telemetry.h        # Estrutura de telemetria e alertas criticos
├── scripts/
│   ├── format.sh / format.ps1     # Checagem e aplicacao de formatacao + #includes
│   ├── lint.sh / lint.ps1         # Execucao de Cppcheck + clang-tidy
│   └── setup-hooks.sh / .ps1      # Ativacao local dos hooks em .githooks/
├── src/
│   ├── bt_transport.c             # Serializacao cJSON e integridade CRC-16
│   ├── jni_bridge.c               # Implementacao JNI para multimidia Android
│   ├── main.c                     # Simulador CLI do conector OBD-II -> Bluetooth
│   ├── obd_protocol.c             # Parser de frames hexadecimais OBD-II
│   └── vehicle_telemetry.c        # Avaliacao de superaquecimento, bateria e DTCs
├── tests/
│   └── test_obd_bt.c              # Suite de testes unitarios com CMocka
├── .clang-format                  # Estilo C11 e ordenacao de #includes
├── .clang-tidy                    # Regras AST (CERT-C, bugprone, naming)
├── .cppcheck-suppressions         # Supressoes documentadas do Cppcheck
├── .editorconfig                  # Padronizacao de encoding e indentacao
├── CMakeLists.txt                 # Build system C11 + alvo Android NDK + CTest
├── CMakePresets.json              # Presets Linux, Windows, ASan/UBSan e Android arm64
├── lefthook.yml                   # Alternativa paralela em Go para Git Hooks
└── vcpkg.json                     # Manifesto declarativo de dependencias (cjson, zlib, cmocka)
```

---

## Como Preparar o Ambiente e Executar

### 1. Pré-requisitos recomendados
- **Compilador C11**: Clang ou GCC (Linux/macOS) ou MSVC / MinGW-w64 (Windows)
- **Build & Dependências**: CMake (>= 3.21), Ninja, vcpkg (`VCPKG_ROOT` configurado)
- **Qualidade**: `clang-format`, `clang-tidy`, `cppcheck`
- **Cross-compile Android (opcional)**: Android NDK (`ANDROID_NDK_HOME` configurado)

### 2. Ativar Proteção de Commits
```bash
# Linux / macOS / Git Bash
./scripts/setup-hooks.sh

# Windows PowerShell
.\scripts\setup-hooks.ps1
```

### 3. Compilar e Testar (com vcpkg)
```bash
cmake --preset dev-linux        # ou dev-windows / ci-asan / android-arm64
cmake --build --preset dev-linux
ctest --test-dir build/dev-linux --output-on-failure
./build/dev-linux/carlink_bridge
```

> **Modo sem vcpkg (FetchContent fallback):**
> ```bash
> cmake -B build/local -DCARLINK_USE_FETCHCONTENT=ON
> cmake --build build/local
> ctest --test-dir build/local --output-on-failure
> ```

### 4. Rodar Formatador e Linters
```bash
# Verificar formatacao e ordem dos #includes
./scripts/format.sh --check     # Windows: .\scripts\format.ps1 -Check

# Rodar Cppcheck + clang-tidy
./scripts/lint.sh               # Windows: .\scripts\lint.ps1
```

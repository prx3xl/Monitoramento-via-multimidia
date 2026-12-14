#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${1:-build/dev-linux}"
FAILED=0

echo "=== [1/2] Executando Cppcheck (analise estatica C11) ==="
if command -v cppcheck >/dev/null 2>&1; then
  cppcheck \
    --enable=warning,style,performance,portability,information \
    --std=c11 \
    --inline-suppr \
    --suppressions-list=.cppcheck-suppressions \
    --error-exitcode=1 \
    -I include \
    src tests
else
  echo "Aviso: cppcheck nao encontrado no PATH." >&2
  FAILED=1
fi

echo "=== [2/2] Executando clang-tidy (analise AST + CERT-C) ==="
if command -v clang-tidy >/dev/null 2>&1; then
  if [[ -f "${BUILD_DIR}/compile_commands.json" ]]; then
    mapfile -t SRC_FILES < <(find src tests -type f -name '*.c' | sort)
    clang-tidy -p "${BUILD_DIR}" "${SRC_FILES[@]}"
  else
    echo "Aviso: ${BUILD_DIR}/compile_commands.json nao encontrado. Rode o CMake antes." >&2
    FAILED=1
  fi
else
  echo "Aviso: clang-tidy nao encontrado no PATH." >&2
  FAILED=1
fi

exit "$FAILED"

#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-fix}"

if ! command -v clang-format >/dev/null 2>&1; then
  echo "Erro: clang-format nao encontrado no PATH." >&2
  exit 1
fi

mapfile -t FILES < <(find include src tests -type f \( -name '*.c' -o -name '*.h' \) | sort)

if [[ ${#FILES[@]} -eq 0 ]]; then
  echo "Nenhum arquivo C/H encontrado."
  exit 0
fi

if [[ "$MODE" == "--check" ]]; then
  echo "Verificando formatacao e ordenacao de #includes com clang-format..."
  clang-format --dry-run --Werror "${FILES[@]}"
  echo "OK: Todos os ${#FILES[@]} arquivos estao formatados corretamente."
else
  echo "Formatando e organizando #includes em ${#FILES[@]} arquivos..."
  clang-format -i "${FILES[@]}"
  echo "Formatacao concluida."
fi

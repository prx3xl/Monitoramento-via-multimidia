#!/usr/bin/env bash
set -euo pipefail

chmod +x .githooks/pre-commit .githooks/commit-msg .githooks/pre-push scripts/format.sh scripts/lint.sh
git config --local core.hooksPath .githooks

echo "Hooks do Git ativados com sucesso via core.hooksPath=.githooks"

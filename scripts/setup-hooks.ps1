$ErrorActionPreference = "Stop"

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    Write-Error "Git nao encontrado no PATH."
    exit 1
}

& git config --local core.hooksPath .githooks
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Hooks do Git ativados com sucesso: core.hooksPath = .githooks"
Write-Host "Pre-requisitos esperados nos hooks: clang-format e cppcheck no PATH."

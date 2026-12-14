param(
    [switch]$Check
)

$ErrorActionPreference = "Stop"

if (-not (Get-Command clang-format -ErrorAction SilentlyContinue)) {
    Write-Error "clang-format nao encontrado no PATH. Instale LLVM (winget install LLVM.LLVM)."
    exit 1
}

$files = Get-ChildItem -Path include, src, tests -Recurse -Include *.c, *.h |
    Sort-Object FullName |
    ForEach-Object { $_.FullName }

if ($files.Count -eq 0) {
    Write-Host "Nenhum arquivo C/H encontrado."
    exit 0
}

if ($Check) {
    Write-Host "Verificando formatacao e ordenacao de #includes com clang-format..."
    & clang-format --dry-run --Werror @files
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Write-Host "OK: Todos os $($files.Count) arquivos estao formatados corretamente."
} else {
    Write-Host "Formatando e organizando #includes em $($files.Count) arquivos..."
    & clang-format -i @files
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Write-Host "Formatacao concluida."
}

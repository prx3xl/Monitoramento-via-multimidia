param(
    [string]$BuildDir = "build/dev-windows"
)

$ErrorActionPreference = "Stop"
$failed = $false

Write-Host "=== [1/2] Executando Cppcheck (analise estatica C11) ==="
if (Get-Command cppcheck -ErrorAction SilentlyContinue) {
    & cppcheck `
        --enable=warning,style,performance,portability,information `
        --std=c11 `
        --inline-suppr `
        --suppressions-list=.cppcheck-suppressions `
        --error-exitcode=1 `
        -I include `
        src tests
    if ($LASTEXITCODE -ne 0) { $failed = $true }
} else {
    Write-Warning "cppcheck nao encontrado no PATH."
    $failed = $true
}

Write-Host "=== [2/2] Executando clang-tidy (analise AST + CERT-C) ==="
if (Get-Command clang-tidy -ErrorAction SilentlyContinue) {
    $compileDb = Join-Path $BuildDir "compile_commands.json"
    if (Test-Path $compileDb) {
        $srcFiles = Get-ChildItem -Path src, tests -Recurse -Filter *.c |
            Sort-Object FullName |
            ForEach-Object { $_.FullName }
        & clang-tidy -p $BuildDir @srcFiles
        if ($LASTEXITCODE -ne 0) { $failed = $true }
    } else {
        Write-Warning "$compileDb nao encontrado. Execute cmake --preset dev-windows antes."
        $failed = $true
    }
} else {
    Write-Warning "clang-tidy nao encontrado no PATH."
    $failed = $true
}

if ($failed) { exit 1 }

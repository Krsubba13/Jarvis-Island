# Только для локальных предварительных сборок с явно указанным сертификатом.
# Проверяем подпись CMS и хеш PE без изменения доверенных корней Windows.
function Test-JarvisPreviewSignature([string]$Path,[string]$Thumbprint) {
    Add-Type -AssemblyName System.Security
    $signature=Get-AuthenticodeSignature -LiteralPath $Path
    if (!$signature.TimeStamperCertificate -or $signature.SignerCertificate.Thumbprint -ne $Thumbprint) {throw "Signer or timestamp missing: $Path"}
    $bytes=[IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Path).Path)
    $header=[BitConverter]::ToInt32($bytes,60)+24
    $directory=switch ([BitConverter]::ToUInt16($bytes,$header)) {
        267 { $header+128 }
        523 { $header+144 }
        default { throw "Invalid PE format" }
    }
    $offset=[BitConverter]::ToInt32($bytes,$directory)
    if ($offset -le $directory+8 -or $offset+[BitConverter]::ToInt32($bytes,$directory+4) -ne $bytes.Length) {throw "Invalid certificate table"}
    $cms=New-Object System.Security.Cryptography.Pkcs.SignedCms
    $blob=New-Object byte[] ($bytes.Length-$offset-8)
    [Array]::Copy($bytes,$offset+8,$blob,0,$blob.Length)
    $cms.Decode($blob)
    $cms.CheckSignature($true)
    if ($cms.SignerInfos.Count -ne 1 -or $cms.SignerInfos[0].Certificate.Thumbprint -ne $Thumbprint) {throw "Unexpected publisher"}
    # У собранных MSVC и Inno файлов секции непрерывны. Поля контрольной
    # суммы и каталога подписи исключены по правилам Authenticode.
    $hash=[Security.Cryptography.SHA256]::Create()
    try {
        $null=$hash.TransformBlock($bytes,0,$header+64,$null,0)
        $null=$hash.TransformBlock($bytes,$header+68,$directory-$header-68,$null,0)
        $null=$hash.TransformBlock($bytes,$directory+8,$offset-$directory-8,$null,0)
        $null=$hash.TransformFinalBlock($bytes,0,0)
        $suffix='30-31-30-0D-06-09-60-86-48-01-65-03-04-02-01-05-00-04-20-'+[BitConverter]::ToString($hash.Hash)
        if (![BitConverter]::ToString($cms.ContentInfo.Content).EndsWith($suffix)) {throw "Signed digest mismatch: $Path"}
    } finally { $hash.Dispose() }
    Write-Host "Verified preview digest and signer (no trust check): $Path"
}

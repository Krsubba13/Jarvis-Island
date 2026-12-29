param([ValidatePattern('^[0-9A-Fa-f]{40}$')][string]$CertificateThumbprint, [switch]$SelfSignedPreview, [switch]$Msix, [string]$Publisher='CN=Jarvis Island')
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$version=(Get-Content VERSION -Raw).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$'){throw 'Invalid version'}
function Invoke-Checked([string]$Program,[string[]]$Arguments){
    & $Program @Arguments
    if($LASTEXITCODE -ne 0){throw "$Program failed ($LASTEXITCODE)"}
}
if(!(Get-Command cmake.exe -ErrorAction SilentlyContinue)){
    $vswhere="${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $root=& $vswhere -latest -products '*' -property installationPath
    $env:Path="$root\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;$env:Path"
}
$compiler=@("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe","${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe") | Where-Object {Test-Path $_} | Select-Object -First 1
if(!$compiler){$compiler=(Get-Command ISCC.exe).Source}
$sdk=Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\signtool.exe" | Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty DirectoryName
if ($SelfSignedPreview) {
    if (!$CertificateThumbprint -or $Msix) {throw 'Preview signing requires a thumbprint and supports EXE only'}
    . "$PSScriptRoot\installer\VerifyPreview.ps1"
}
function Set-IslandSignature([string]$Path){
    if($CertificateThumbprint){
        Invoke-Checked "$sdk\signtool.exe" @('sign','/sha1',$CertificateThumbprint,'/fd','SHA256','/tr','http://timestamp.digicert.com','/td','SHA256',$Path)
        if ($SelfSignedPreview) {Test-JarvisPreviewSignature $Path $CertificateThumbprint}
        else {Invoke-Checked "$sdk\signtool.exe" @('verify','/pa',$Path)}
    }
}
Invoke-Checked cmake @('-S','.','-B','build','-A','x64')
Invoke-Checked cmake @('--build','build','--config','Release','--parallel')
Invoke-Checked ctest @('--test-dir','build','-C','Release','--output-on-failure')
Set-IslandSignature 'build\Release\JarvisIsland.exe'
$flags=@('/Qp',"/DIslandVersion=$version")
if ($CertificateThumbprint) {
    $flags+='/DEnableSigning'
    $flags+=('/SJarvisSign=$q'+$sdk+'\signtool.exe$q sign /sha1 '+$CertificateThumbprint+' /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 $f')
}
Invoke-Checked $compiler ($flags+'installer\Island.iss')
if ($SelfSignedPreview) {Test-JarvisPreviewSignature 'dist\JarvisIsland_Setup.exe' $CertificateThumbprint}
elseif ($CertificateThumbprint) {Invoke-Checked "$sdk\signtool.exe" @('verify','/pa','dist\JarvisIsland_Setup.exe')}
$release="JarvisIsland_Setup_v${version}_x64.exe"
Copy-Item dist\JarvisIsland_Setup.exe "dist\$release" -Force
$hash=(Get-FileHash "dist\$release" -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  $release" | Set-Content dist\SHA256SUMS.txt -Encoding ascii
if($Msix){
    $folder="build\package-$([guid]::NewGuid())"
    New-Item -ItemType Directory -Path $folder | Out-Null
    Copy-Item build\Release\JarvisIsland.exe,LICENSE $folder
    [xml]$manifest=Get-Content installer\AppxManifest.xml -Raw
    $manifest.Package.Identity.Version="$version.0"
    $manifest.Package.Identity.Publisher=$Publisher
    $manifest.Save("$PWD\$folder\AppxManifest.xml")
    Add-Type -AssemblyName System.Drawing
    foreach($size in 44,50,150){
        $icon=[Drawing.Icon]::new("$PWD\src\island.ico",$size,$size)
        $bitmap=[Drawing.Bitmap]::new($icon.ToBitmap(),$size,$size)
        $bitmap.Save("$PWD\$folder\Logo$size.png",[Drawing.Imaging.ImageFormat]::Png)
        $bitmap.Dispose()
        $icon.Dispose()
    }
    Invoke-Checked "$sdk\makeappx.exe" @('pack','/d',$folder,'/p','dist\JarvisIsland.msix','/o')
    Set-IslandSignature 'dist\JarvisIsland.msix'
}
Get-Item "dist\$release" | Select-Object Name,Length
Get-Content dist\SHA256SUMS.txt

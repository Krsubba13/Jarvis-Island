# Векторный значок Windows 11. Каждую плотность отрисовываем отдельно.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
function Add-RoundedBox($Graphics,$X,$Y,$Width,$Height,$Radius,$Start,$End) {
    $path=New-Object System.Drawing.Drawing2D.GraphicsPath
    $rect=[Drawing.RectangleF]::new($X-1,$Y-1,$Width+2,$Height+2)
    $brush=[Drawing.Drawing2D.LinearGradientBrush]::new($rect,
        [Drawing.ColorTranslator]::FromHtml($Start),[Drawing.ColorTranslator]::FromHtml($End),65.0)
    try {
        $d=$Radius*2
        $path.AddArc($X,$Y,$d,$d,180,90)
        $path.AddArc(($X+$Width-$d),$Y,$d,$d,270,90)
        $path.AddArc(($X+$Width-$d),($Y+$Height-$d),$d,$d,0,90)
        $path.AddArc($X,($Y+$Height-$d),$d,$d,90,90)
        $path.CloseFigure()
        $Graphics.FillPath($brush,$path)
    } finally { $path.Dispose(); $brush.Dispose() }
}
$sizes=16,20,24,32,40,48,64,96,128,256

$images=New-Object 'System.Collections.Generic.List[byte[]]'
foreach ($size in $sizes) {
    $image=New-Object Drawing.Bitmap $size,$size
    $canvas=[Drawing.Graphics]::FromImage($image)
    $stream=New-Object IO.MemoryStream
    try {
        $canvas.SmoothingMode='AntiAlias'
        $canvas.ScaleTransform(($size/64),($size/64))
        # Два плавающих слоя и контрастная волна читаются даже в трее.
        Add-RoundedBox $canvas 10 7 44 31 15 '#77F5FF' '#0073E7'
        Add-RoundedBox $canvas 6 13 52 33 16 '#419FFF' '#5331D2'
        Add-RoundedBox $canvas 1 19 62 37 18 '#769BFF' '#4A17B9'
        Add-RoundedBox $canvas 2 20 60 34 17 '#175CE3' '#8820E1'
        for($i=0;$i -lt 5;$i++){
            $h=@(8,16,24,14,8)[$i]
            Add-RoundedBox $canvas (14+8*$i) (37-$h/2) 4 $h 2 '#FFFFFF' '#C4F9FF'
        }
        $image.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
        $images.Add($stream.ToArray())
    } finally { $stream.Dispose(); $canvas.Dispose(); $image.Dispose() }
}
$file=[IO.File]::Create((Join-Path $PSScriptRoot '..\src\island.ico'))
$writer=New-Object IO.BinaryWriter $file
try {
    $writer.Write([uint16]0); $writer.Write([uint16]1); $writer.Write([uint16]$sizes.Count)
    $offset=6+16*$sizes.Count
    for ($i=0;$i -lt $sizes.Count;$i++) {
        $side=[byte]($sizes[$i]%256)
        $writer.Write($side); $writer.Write($side); $writer.Write([uint16]0)
        $writer.Write([uint16]1); $writer.Write([uint16]32)
        $writer.Write([int]$images[$i].Length); $writer.Write([int]$offset)
        $offset+=$images[$i].Length
    }
    foreach ($bytes in $images) { $writer.Write([byte[]]$bytes) }
} finally { $writer.Dispose(); $file.Dispose() }

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$frames = foreach ($size in 16,24,32,48,64,128,256) {
    $bitmap = [Drawing.Bitmap]::new($size,$size)
    $g = [Drawing.Graphics]::FromImage($bitmap)
    $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.ScaleTransform($size/64.0,$size/64.0)
    $path = [Drawing.Drawing2D.GraphicsPath]::new()
    $path.AddArc(1,1,26,26,180,90)
    $path.AddArc(37,1,26,26,270,90)
    $path.AddArc(37,37,26,26,0,90)
    $path.AddArc(1,37,26,26,90,90)
    $path.CloseFigure()
    $paint = [Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Rectangle]::new(0,0,64,64),[Drawing.Color]::FromArgb(23,101,210),[Drawing.Color]::FromArgb(26,48,127),55)
    $g.FillPath($paint,$path)
    $path.Reset()
    $path.AddArc(18,9,10,10,180,90)
    $path.AddArc(36,9,10,10,270,90)
    $path.AddArc(36,45,10,10,0,90)
    $path.AddArc(18,45,10,10,90,90)
    $path.CloseFigure()
    $white = [Drawing.Pen]::new([Drawing.Color]::White,4)
    $g.DrawPath($white,$path)
    $g.FillEllipse([Drawing.Brushes]::White,29,46,6,4)
    $mint = [Drawing.Pen]::new([Drawing.Color]::FromArgb(108,255,216),4.3)
    $mint.StartCap = $mint.EndCap = [Drawing.Drawing2D.LineCap]::Round
    $g.DrawLine($mint,25,31,30,36)
    $g.DrawLine($mint,30,36,39,25)
    $stream = [IO.MemoryStream]::new()
    $bitmap.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
    [pscustomobject]@{Size=$size; Data=$stream.ToArray()}
    foreach($item in $stream,$paint,$white,$mint,$path,$g,$bitmap){$item.Dispose()}
}
$out = [IO.BinaryWriter]::new([IO.File]::Create((Join-Path $PSScriptRoot '..\build\pingate.ico')))
try {
    $out.Write([uint16]0)
    $out.Write([uint16]1)
    $out.Write([uint16]$frames.Count)
    $offset = 6 + $frames.Count*16
    foreach($frame in $frames){
        $out.Write([byte]($frame.Size%256))
        $out.Write([byte]($frame.Size%256))
        $out.Write([uint16]0)
        $out.Write([uint16]1)
        $out.Write([uint16]32)
        $out.Write([uint32]$frame.Data.Length)
        $out.Write([uint32]$offset)
        $offset += $frame.Data.Length
    }
    foreach($frame in $frames){$out.Write([byte[]]$frame.Data)}
} finally { $out.Dispose() }

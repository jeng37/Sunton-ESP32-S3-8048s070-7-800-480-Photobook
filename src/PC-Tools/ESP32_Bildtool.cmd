<# : Batch-Teil - startet den PowerShell-Teil dieser Datei
@echo off
setlocal
set "ESP32TOOL_SELF=%~f0"
powershell -NoProfile -ExecutionPolicy Bypass -STA -Command "Invoke-Expression ([System.IO.File]::ReadAllText($env:ESP32TOOL_SELF, [System.Text.Encoding]::UTF8))"
endlocal
goto :eof
#>
# ======================================================================
#  ESP32 Bild-Tool (Windows)  -  Sunton 7" TFT 800x480 (ESP32-8048S070)
#  Alles in einer Datei, keine Installation noetig (PowerShell + .NET).
#  Doppelklick auf ESP32_Bildtool.cmd startet die Oberflaeche.
#
#  • Analysieren   (Groesse, Format, Progressive, EXIF-Rotation, Farbtiefe)
#  • Aufbereiten   (immer genau 800x480, bildschirmfuellend, EXIF-Drehung anwenden, Baseline-JPG
#                   ohne Metadaten, PNG -> JPG, Transparenz -> schwarz)
#  • Umbenennen    (fortlaufend 1.jpg, 2.jpg, ... - kollisionssicher)
#  • Fernseher     (zusaetzlich 4K-Version 3840x2160 im Unterordner tv/, DLNA)
# ======================================================================

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

# Konsolenfenster ausblenden
try {
    Add-Type -Name Win -Namespace Esp32Native -MemberDefinition @'
[DllImport("kernel32.dll")] public static extern IntPtr GetConsoleWindow();
[DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int n);
'@
    [void][Esp32Native.Win]::ShowWindow([Esp32Native.Win]::GetConsoleWindow(), 0)
} catch {}

$DisplayW  = 800
$TvW = 3840; $TvH = 2160; $TvSubdir = 'tv'   # 4K-Version fuer den Fernseher (DLNA)
$DisplayH  = 480
$OutSubdir = 'esp32_800x480'
$TmpPrefix = '__esp32tmp_'
$Exts      = @('.jpg', '.jpeg', '.png')
$ModeNames = @('Ganzes Bild + unscharfer Hintergrund – nichts abgeschnitten (empfohlen)',
               'Zuschneiden – mittig, füllt das Display',
               'Ganzes Bild – mit schwarzem Rand')
$ModeKeys  = @('blur', 'crop', 'pad')
$script:LastOut = $null

# ---------------------------------------------------------------------
# Bildfunktionen
# ---------------------------------------------------------------------
function Get-NaturalKey([string]$name) {
    [regex]::Replace($name.ToLower(), '\d+', { param($m) $m.Value.PadLeft(12, '0') })
}

function Get-ImageFiles([string]$folder) {
    if (-not $folder -or -not (Test-Path -LiteralPath $folder -PathType Container)) { return @() }
    $f = Get-ChildItem -LiteralPath $folder -File | Where-Object {
        ($Exts -contains $_.Extension.ToLower()) -and -not $_.Name.StartsWith($TmpPrefix)
    }
    return @($f | Sort-Object { Get-NaturalKey $_.Name })
}

function Open-ImageNoLock([string]$path) {
    # Ueber MemoryStream laden, damit die Datei nicht gesperrt wird
    $bytes = [System.IO.File]::ReadAllBytes($path)
    $ms = New-Object System.IO.MemoryStream(, $bytes)
    $img = [System.Drawing.Image]::FromStream($ms)
    return @{ Img = $img; Stream = $ms }
}

function Test-ProgressiveJpeg([string]$path) {
    try { $b = [System.IO.File]::ReadAllBytes($path) } catch { return $false }
    if ($b.Length -lt 4 -or $b[0] -ne 0xFF -or $b[1] -ne 0xD8) { return $false }
    $i = 2
    while ($i -lt $b.Length - 3) {
        if ($b[$i] -ne 0xFF) { $i++; continue }
        $m = [int]$b[$i + 1]
        if ($m -eq 0xFF) { $i++; continue }
        if ($m -ge 0xC0 -and $m -le 0xCF -and $m -ne 0xC4 -and $m -ne 0xC8 -and $m -ne 0xCC) {
            return ($m -eq 0xC2 -or $m -eq 0xC6 -or $m -eq 0xCA -or $m -eq 0xCE)
        }
        if ($m -eq 0xDA) { return $false }
        if ($m -eq 0x01 -or ($m -ge 0xD0 -and $m -le 0xD8)) { $i += 2; continue }
        $len = [int]$b[$i + 2] * 256 + [int]$b[$i + 3]
        $i += 2 + $len
    }
    return $false
}

function Get-Orientation($img) {
    if ($img.PropertyIdList -contains 0x0112) {
        return [int][BitConverter]::ToUInt16($img.GetPropertyItem(0x0112).Value, 0)
    }
    return $null
}

function Get-ImageInfo([System.IO.FileInfo]$f) {
    $r = [ordered]@{ W = 0; H = 0; Format = '?'; Prog = $false; Orient = $null
                     Bits = '?'; KB = [math]::Round($f.Length / 1KB, 1); Problems = @() }
    try {
        $o = Open-ImageNoLock $f.FullName
        try {
            $img = $o.Img
            $r.W = $img.Width; $r.H = $img.Height
            $g = $img.RawFormat.Guid
            if     ($g -eq [System.Drawing.Imaging.ImageFormat]::Jpeg.Guid) { $r.Format = 'JPEG' }
            elseif ($g -eq [System.Drawing.Imaging.ImageFormat]::Png.Guid)  { $r.Format = 'PNG' }
            else   { $r.Format = 'Andere' }
            $r.Bits = "$([System.Drawing.Image]::GetPixelFormatSize($img.PixelFormat))-bit"
            $r.Orient = Get-Orientation $img
        } finally { $o.Img.Dispose(); $o.Stream.Dispose() }
        if ($r.Format -eq 'JPEG') { $r.Prog = Test-ProgressiveJpeg $f.FullName }
    } catch {
        $r.Problems += 'nicht lesbar'
        return [pscustomobject]$r
    }
    if ($r.W -gt $DisplayW -or $r.H -gt $DisplayH) { $r.Problems += 'zu groß' }
    elseif ($r.W -ne $DisplayW -or $r.H -ne $DisplayH) { $r.Problems += 'nicht bildschirmfüllend' }
    if ($r.Format -ne 'JPEG') { $r.Problems += $r.Format }
    if ($r.Prog) { $r.Problems += 'progressive' }
    if ($null -ne $r.Orient -and $r.Orient -ne 1) { $r.Problems += "EXIF-Drehung $($r.Orient)" }
    if ($r.Format -eq 'JPEG' -and $r.Bits -ne '24-bit' -and $r.Bits -ne '8-bit') { $r.Problems += "Farbtiefe $($r.Bits)" }
    return [pscustomobject]$r
}

function Invoke-ExifRotation($img) {
    $o = Get-Orientation $img
    $t = switch ($o) {
        2 { 'RotateNoneFlipX' }   3 { 'Rotate180FlipNone' }
        4 { 'Rotate180FlipX' }    5 { 'Rotate90FlipX' }
        6 { 'Rotate90FlipNone' }  7 { 'Rotate270FlipX' }
        8 { 'Rotate270FlipNone' } default { $null }
    }
    if ($t) { $img.RotateFlip([System.Drawing.RotateFlipType]::$t) }
}

function Convert-ForDisplay([string]$src, [string]$dst, [string]$mode, [int]$quality, [bool]$asJpeg, [int]$W = $DisplayW, [int]$H = $DisplayH, [int]$blur = 2) {
    $o = Open-ImageNoLock $src
    try {
        $img = $o.Img
        Invoke-ExifRotation $img
        $sw = $img.Width; $sh = $img.Height

        if ($mode -eq 'crop') {
            $scale = [math]::Max($W / $sw, $H / $sh)
            $dw = [int][math]::Round($sw * $scale); $dh = [int][math]::Round($sh * $scale)
            $cw = $W; $ch = $H
            $dx = [int][math]::Floor(($W - $dw) / 2); $dy = [int][math]::Floor(($H - $dh) / 2)
        } else {
            # immer auf die maximale Groesse bringen (verkleinern UND vergroessern)
            $scale = [math]::Min($W / $sw, $H / $sh)
            $dw = [math]::Max(1, [int][math]::Round($sw * $scale))
            $dh = [math]::Max(1, [int][math]::Round($sh * $scale))
            if ($mode -eq 'pad' -or $mode -eq 'blur') {
                $cw = $W; $ch = $H
                $dx = [int][math]::Floor(($W - $dw) / 2); $dy = [int][math]::Floor(($H - $dh) / 2)
            } else {
                $cw = $dw; $ch = $dh; $dx = 0; $dy = 0
            }
        }

        $bmp = New-Object System.Drawing.Bitmap($cw, $ch, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
        try {
            $g = [System.Drawing.Graphics]::FromImage($bmp)
            try {
                $g.Clear([System.Drawing.Color]::Black)
                if ($mode -eq 'blur' -and ($dw -lt $cw -or $dh -lt $ch)) {
                    # Hintergrund: dasselbe Bild bildschirmfuellend, stark verkleinert,
                    # wieder vergroessert (= weich) und abgedunkelt
                    $c = [math]::Max($W / $sw, $H / $sh)
                    $bw = $W / $c; $bh = $H / $c
                    $div = switch ($blur) { 1 { 10 } 3 { 56 } default { 20 } }   # 1 = leicht, 2 = mittel, 3 = stark
                    $small = New-Object System.Drawing.Bitmap([int]($W / $div), [int]($H / $div), [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
                    $gs = [System.Drawing.Graphics]::FromImage($small)
                    $gs.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                    $gs.DrawImage($img, (New-Object System.Drawing.Rectangle(0, 0, $small.Width, $small.Height)),
                                  [single](($sw - $bw) / 2), [single](($sh - $bh) / 2), [single]$bw, [single]$bh, [System.Drawing.GraphicsUnit]::Pixel)
                    $gs.Dispose()
                    $ab = New-Object System.Drawing.Imaging.ImageAttributes
                    $ab.SetWrapMode([System.Drawing.Drawing2D.WrapMode]::TileFlipXY)
                    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBilinear
                    $g.DrawImage($small, (New-Object System.Drawing.Rectangle(0, 0, $cw, $ch)), 0, 0, $small.Width, $small.Height, [System.Drawing.GraphicsUnit]::Pixel, $ab)
                    $ab.Dispose(); $small.Dispose()
                    $dark = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(115, 0, 0, 0))
                    $g.FillRectangle($dark, 0, 0, $cw, $ch)
                    $dark.Dispose()
                }
                $g.InterpolationMode  = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                $g.SmoothingMode      = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
                $g.PixelOffsetMode    = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
                $g.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
                $attr = New-Object System.Drawing.Imaging.ImageAttributes
                $attr.SetWrapMode([System.Drawing.Drawing2D.WrapMode]::TileFlipXY)
                $rect = New-Object System.Drawing.Rectangle($dx, $dy, $dw, $dh)
                $g.DrawImage($img, $rect, 0, 0, $img.Width, $img.Height, [System.Drawing.GraphicsUnit]::Pixel, $attr)
                $attr.Dispose()
            } finally { $g.Dispose() }

            # Neues Bitmap = keine EXIF-Daten; GDI+ speichert Baseline-JPEG
            if ($asJpeg) {
                $codec = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq 'image/jpeg' }
                $ep = New-Object System.Drawing.Imaging.EncoderParameters(1)
                $ep.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter([System.Drawing.Imaging.Encoder]::Quality, [long]$quality)
                $bmp.Save($dst, $codec, $ep)
                $ep.Dispose()
            } else {
                $bmp.Save($dst, [System.Drawing.Imaging.ImageFormat]::Png)
            }
            return "${cw}x${ch}"
        } finally { $bmp.Dispose() }
    } finally { $o.Img.Dispose(); $o.Stream.Dispose() }
}

# ---------------------------------------------------------------------
# GUI
# ---------------------------------------------------------------------
$startFolder = if ($env:ESP32TOOL_SELF) { Split-Path -Parent $env:ESP32TOOL_SELF } else { (Get-Location).Path }

$form = New-Object System.Windows.Forms.Form
$form.Text = 'ESP32 Bild-Tool – 800x480 (ESP32-8048S070)'
$form.ClientSize = New-Object System.Drawing.Size(1000, 700)
$form.MinimumSize = New-Object System.Drawing.Size(880, 600)
$form.StartPosition = 'CenterScreen'
$form.Font = New-Object System.Drawing.Font('Segoe UI', 9)

function New-Ctl($type, $x, $y, $w, $h, $anchor, $text) {
    $c = New-Object "System.Windows.Forms.$type"
    $c.Location = New-Object System.Drawing.Point($x, $y)
    $c.Size = New-Object System.Drawing.Size($w, $h)
    if ($anchor) { $c.Anchor = $anchor }
    if ($null -ne $text) { $c.Text = $text }
    return $c
}

$lblFolder  = New-Ctl Label   10 15  80 20 'Top,Left' 'Bildordner:'
$txtFolder  = New-Ctl TextBox 90 12 670 24 'Top,Left,Right' $startFolder
$btnBrowse  = New-Ctl Button 770 10 110 27 'Top,Right' 'Durchsuchen…'
$btnAnalyze = New-Ctl Button 885 10 105 27 'Top,Right' 'Analysieren'
$lblView    = New-Ctl Label   10 44 980 20 'Top,Left,Right' ''

$list = New-Ctl ListView 10 66 980 266 'Top,Bottom,Left,Right' $null
$list.View = 'Details'; $list.FullRowSelect = $true; $list.GridLines = $true
foreach ($col in @(@('Datei', 250), @('Größe', 85), @('Format', 65), @('Progressive', 80),
                   @('Farbtiefe', 75), @('EXIF-Orient.', 85), @('KB', 65), @('Status', 255))) {
    [void]$list.Columns.Add($col[0], $col[1])
}

$grp = New-Ctl GroupBox 10 340 980 136 'Bottom,Left,Right' 'Optionen'
$lblMode  = New-Ctl Label 12 26 50 20 $null 'Modus:'
$cmbMode  = New-Ctl ComboBox 65 22 360 24 $null $null
$cmbMode.DropDownStyle = 'DropDownList'
foreach ($m in $ModeNames) { [void]$cmbMode.Items.Add($m) }
$cmbMode.SelectedIndex = 0
$lblQual  = New-Ctl Label 450 26 85 20 $null 'JPG-Qualität:'
$numQual  = New-Ctl NumericUpDown 540 22 60 24 $null $null
$numQual.Minimum = 50; $numQual.Maximum = 100; $numQual.Value = 90
$chkRename    = New-Ctl CheckBox 12  54 300 22 $null 'Fortlaufend umbenennen (1.jpg, 2.jpg …)'
$chkPng       = New-Ctl CheckBox 330 54 200 22 $null 'PNG in JPG umwandeln'
$chkClear     = New-Ctl CheckBox 12  80 310 22 $null "Unterordner „$OutSubdir“ vorher leeren"
$chkOverwrite = New-Ctl CheckBox 330 80 320 22 $null 'Originale überschreiben (kein Unterordner)'
$lblBlur  = New-Ctl Label 660 108 130 20 $null 'Hintergrund-Unschärfe:'
$cmbBlur  = New-Ctl ComboBox 795 104 110 24 $null $null
$cmbBlur.DropDownStyle = 'DropDownList'
foreach ($b in @('leicht', 'mittel', 'stark')) { [void]$cmbBlur.Items.Add($b) }
$cmbBlur.SelectedIndex = 1
$chkTv        = New-Ctl CheckBox 12 106 640 22 $null "📺 Zusätzlich 4K-Version für den Fernseher (${TvW}x${TvH}, Unterordner „$TvSubdir“)"
$chkRename.Checked = $true; $chkPng.Checked = $true; $chkClear.Checked = $true; $chkTv.Checked = $true
$grp.Controls.AddRange(@($lblMode, $cmbMode, $lblQual, $numQual, $chkRename, $chkPng, $chkClear, $chkOverwrite, $chkTv, $lblBlur, $cmbBlur))

$btnRun    = New-Ctl Button 10  484 210 30 'Bottom,Left' '▶  Für Display aufbereiten'
$btnRename = New-Ctl Button 226 484 190 30 'Bottom,Left' 'Nur umbenennen (1, 2, 3 …)'
$btnOpen   = New-Ctl Button 422 484 160 30 'Bottom,Left' 'Ausgabeordner öffnen'
$progress  = New-Ctl ProgressBar 592 488 398 22 'Bottom,Left,Right' $null

$txtLog = New-Ctl TextBox 10 522 980 168 'Bottom,Left,Right' $null
$txtLog.Multiline = $true; $txtLog.ReadOnly = $true; $txtLog.ScrollBars = 'Both'; $txtLog.WordWrap = $false
$txtLog.Font = New-Object System.Drawing.Font('Consolas', 9)
$txtLog.BackColor = [System.Drawing.Color]::White

$form.Controls.AddRange(@($lblFolder, $txtFolder, $btnBrowse, $btnAnalyze, $lblView, $list, $grp,
                          $btnRun, $btnRename, $btnOpen, $progress, $txtLog))

# ---------- Hilfsfunktionen GUI ----------
function Write-Log([string]$t) {
    $txtLog.AppendText($t + [Environment]::NewLine)
    [System.Windows.Forms.Application]::DoEvents()
}

function Set-Busy([bool]$busy) {
    $btnRun.Enabled = -not $busy; $btnRename.Enabled = -not $busy
    $btnAnalyze.Enabled = -not $busy; $btnBrowse.Enabled = -not $busy
    $form.Cursor = if ($busy) { [System.Windows.Forms.Cursors]::WaitCursor } else { [System.Windows.Forms.Cursors]::Default }
}

function Show-Analysis([string]$folder) {
    $list.BeginUpdate()
    $list.Items.Clear()
    $files = @(Get-ImageFiles $folder)
    $ok = 0
    foreach ($f in $files) {
        $i = Get-ImageInfo $f
        $good = ($i.Problems.Count -eq 0)
        if ($good) { $ok++ }
        $item = New-Object System.Windows.Forms.ListViewItem($f.Name)
        $orient = if ($null -ne $i.Orient) { "$($i.Orient)" } else { '–' }
        $status = if ($good) { '✔ ESP32-tauglich' } else { '✘ ' + ($i.Problems -join ', ') }
        foreach ($v in @("$($i.W)x$($i.H)", $i.Format, $(if ($i.Prog) { 'ja' } else { 'nein' }),
                         $i.Bits, $orient, "$($i.KB)", $status)) { [void]$item.SubItems.Add([string]$v) }
        $item.ForeColor = if ($good) { [System.Drawing.Color]::FromArgb(26, 127, 55) } else { [System.Drawing.Color]::FromArgb(198, 40, 40) }
        [void]$list.Items.Add($item)
    }
    $list.EndUpdate()
    if (Test-Path -LiteralPath $folder -PathType Container) {
        $lblView.Text = "Ansicht: $folder   —   $($files.Count) Bilder, $ok ESP32-tauglich"
    } else {
        $lblView.Text = 'Kein gültiger Ordner gewählt.'
    }
}

function Get-ValidFolder {
    $f = $txtFolder.Text.Trim()
    if (-not (Test-Path -LiteralPath $f -PathType Container)) {
        [void][System.Windows.Forms.MessageBox]::Show('Bitte einen gültigen Bildordner wählen.', 'Ordner', 'OK', 'Warning')
        return $null
    }
    return $f
}

# ---------- Aufbereiten ----------
function Invoke-Processing {
    $folder = Get-ValidFolder
    if (-not $folder) { return }
    $files = @(Get-ImageFiles $folder)
    if ($files.Count -eq 0) {
        [void][System.Windows.Forms.MessageBox]::Show('Im Ordner sind keine JPG/JPEG/PNG-Dateien.', 'Keine Bilder')
        return
    }
    $overwrite = $chkOverwrite.Checked
    if ($overwrite) {
        $r = [System.Windows.Forms.MessageBox]::Show(
            "Die Originalbilder werden ersetzt und können nicht wiederhergestellt werden.`n`nFortfahren?",
            'Originale überschreiben?', 'YesNo', 'Warning')
        if ($r -ne 'Yes') { return }
    }

    Set-Busy $true
    $txtLog.Clear()
    try {
        $outDir = if ($overwrite) { $folder } else { Join-Path $folder $OutSubdir }
        if (-not (Test-Path -LiteralPath $outDir)) { [void](New-Item -ItemType Directory -Path $outDir) }
        $tvDir = Join-Path $outDir $TvSubdir
        $doTv = $chkTv.Checked
        if ($doTv -and -not (Test-Path -LiteralPath $tvDir)) { [void](New-Item -ItemType Directory -Path $tvDir) }
        if (-not $overwrite -and $chkClear.Checked) {
            foreach ($x in @(Get-ImageFiles $outDir)) { Remove-Item -LiteralPath $x.FullName -Force }
            foreach ($x in @(Get-ImageFiles $tvDir)) { Remove-Item -LiteralPath $x.FullName -Force }
            Write-Log "Ausgabeordner geleert: $outDir"
        }

        $mode = $ModeKeys[$cmbMode.SelectedIndex]
        $quality = [int]$numQual.Value
        $blur = $cmbBlur.SelectedIndex + 1
        $done = New-Object System.Collections.ArrayList
        $used = @{}
        $progress.Maximum = $files.Count; $progress.Value = 0
        Write-Log "Verarbeite $($files.Count) Bilder -> $outDir"

        $i = 0
        foreach ($f in $files) {
            $i++
            $ext = $f.Extension.ToLower()
            $asJpeg = ($ext -ne '.png') -or $chkPng.Checked
            $outExt = if ($asJpeg) { '.jpg' } else { '.png' }
            $final = if ($chkRename.Checked) { "$i$outExt" } else { $f.BaseName + $outExt }
            $base = [System.IO.Path]::GetFileNameWithoutExtension($final); $n = 2
            while ($used.ContainsKey($final)) { $final = "${base}_$n$outExt"; $n++ }
            $used[$final] = $true
            $tmp = Join-Path $outDir "$TmpPrefix$i$outExt"
            try {
                $size = Convert-ForDisplay $f.FullName $tmp $mode $quality $asJpeg $DisplayW $DisplayH $blur
                [void]$done.Add(@{ Tmp = $tmp; Final = $final; Src = $f.FullName })
                $tvInfo = ''
                if ($doTv) {
                    # 4K-Version fuer den Fernseher: ganzes Bild + unscharfer Hintergrund, gleicher Name
                    $tvName = [System.IO.Path]::GetFileNameWithoutExtension($final) + '.jpg'
                    [void](Convert-ForDisplay $f.FullName (Join-Path $tvDir $tvName) 'blur' 92 $true $TvW $TvH $blur)
                    $tvInfo = "  + $TvSubdir/$tvName (${TvW}x${TvH})"
                }
                Write-Log ("OK      {0}  ->  {1}  ({2}){3}" -f $f.Name, $final, $size, $tvInfo)
            } catch {
                Write-Log ("FEHLER  {0}: {1}" -f $f.Name, $_.Exception.Message)
            }
            $progress.Value = $i
        }

        # Abschluss: erst Originale entfernen (bei Ueberschreiben), dann Temp-Dateien umbenennen
        if ($overwrite) { foreach ($d in $done) { Remove-Item -LiteralPath $d.Src -Force } }
        foreach ($d in $done) {
            $target = Join-Path $outDir $d.Final
            if ($overwrite -and (Test-Path -LiteralPath $target)) {
                $alt = Join-Path $outDir ([System.IO.Path]::GetFileNameWithoutExtension($d.Final) + '_alt' + [System.IO.Path]::GetExtension($d.Final))
                Move-Item -LiteralPath $target -Destination $alt -Force
                Write-Log "Hinweis: vorhandene Datei $($d.Final) gesichert als $(Split-Path -Leaf $alt)"
            }
            Move-Item -LiteralPath $d.Tmp -Destination $target -Force
        }
        Write-Log "✅ Fertig: $($done.Count) von $($files.Count) Bildern aufbereitet."
        $script:LastOut = $outDir
        Show-Analysis $outDir
    } catch {
        Write-Log "FEHLER: $($_.Exception.Message)"
    } finally {
        Set-Busy $false
    }
}

# ---------- Nur umbenennen ----------
function Invoke-RenameOnly {
    $folder = Get-ValidFolder
    if (-not $folder) { return }
    $files = @(Get-ImageFiles $folder)
    if ($files.Count -eq 0) {
        [void][System.Windows.Forms.MessageBox]::Show('Im Ordner sind keine JPG/JPEG/PNG-Dateien.', 'Keine Bilder')
        return
    }
    $r = [System.Windows.Forms.MessageBox]::Show(
        "$($files.Count) Bilder in`n$folder`nwerden in 1, 2, 3 … umbenannt (natürlich sortiert).`n`nFortfahren?",
        'Umbenennen', 'YesNo', 'Question')
    if ($r -ne 'Yes') { return }
    $txtLog.Clear()
    $moved = @()
    try {
        $i = 0
        foreach ($f in $files) {
            $i++
            $ext = $f.Extension.ToLower()
            $tmp = "$TmpPrefix$i$ext"
            Rename-Item -LiteralPath $f.FullName -NewName $tmp
            $moved += , @($tmp, "$i$ext", $f.Name)
        }
        foreach ($m in $moved) {
            Move-Item -LiteralPath (Join-Path $folder $m[0]) -Destination (Join-Path $folder $m[1]) -Force
            Write-Log "Umbenannt: $($m[2])  ->  $($m[1])"
        }
        Write-Log "✅ Fertig! $($moved.Count) Dateien umbenannt."
    } catch {
        Write-Log "FEHLER: $($_.Exception.Message)"
    }
    Show-Analysis $folder
}

# ---------- Events ----------
$btnBrowse.Add_Click({
    $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
    $dlg.Description = 'Bildordner wählen'
    if (Test-Path -LiteralPath $txtFolder.Text) { $dlg.SelectedPath = $txtFolder.Text }
    if ($dlg.ShowDialog($form) -eq 'OK') {
        $txtFolder.Text = $dlg.SelectedPath
        Show-Analysis $dlg.SelectedPath
    }
})
$btnAnalyze.Add_Click({ Show-Analysis $txtFolder.Text.Trim() })
$txtFolder.Add_KeyDown({ if ($_.KeyCode -eq 'Enter') { Show-Analysis $txtFolder.Text.Trim(); $_.SuppressKeyPress = $true } })
$btnRun.Add_Click({ Invoke-Processing })
$btnRename.Add_Click({ Invoke-RenameOnly })
$btnOpen.Add_Click({
    $p = $script:LastOut
    if (-not $p) { $p = Join-Path $txtFolder.Text.Trim() $OutSubdir }
    if (-not (Test-Path -LiteralPath $p)) { $p = $txtFolder.Text.Trim() }
    if (Test-Path -LiteralPath $p) { Start-Process explorer.exe -ArgumentList "`"$p`"" }
})
$form.Add_Shown({ Show-Analysis $txtFolder.Text })

try {
    [void]$form.ShowDialog()
} catch {
    [void][System.Windows.Forms.MessageBox]::Show("Unerwarteter Fehler:`n$($_.Exception.Message)", 'ESP32 Bild-Tool', 'OK', 'Error')
}

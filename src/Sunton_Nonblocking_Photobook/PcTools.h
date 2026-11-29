// ============================================================
// 💻 PC-Werkzeuge zum Herunterladen ueber das Webinterface (/prep)
//    PCTOOL_WIN_CMD  -> /tools/ESP32_Bildtool.cmd  (Bild-Tool Windows, Doppelklick)
//    PCTOOL_LINUX_PY -> /tools/esp32_bildtool.py   (Bild-Tool Linux, Python 3 + Tk + Pillow)
//    PCTOOL_SRV_CMD  -> /tools/Bildserver.cmd      (Bildserver Windows, Doppelklick)
//    PCTOOL_SRV_PY   -> /tools/bildserver.py       (Bildserver Linux/Windows, Python 3)
// Inhalt 1:1 aus den Dateien uebernommen. Die .cmd-Dateien werden beim
// Senden automatisch mit CRLF-Zeilenenden ausgeliefert (Windows braucht das).
// ============================================================
#pragma once







static const char PCTOOL_WIN_CMD[] PROGMEM = R"PCTOOL(<# : Batch-Teil - startet den PowerShell-Teil dieser Datei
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
)PCTOOL";

static const char PCTOOL_LINUX_PY[] PROGMEM = R"PCTOOL(#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ESP32 Bild-Tool  –  für Sunton 7" TFT 800x480 (ESP32-8048S070)
==================================================================
Alles in einer Datei:
  • Analysieren   (Größe, Format, Progressive/Interlace, EXIF-Rotation, Farbtiefe)
  • Aufbereiten   (immer genau 800x480, bildschirmfüllend zugeschnitten, EXIF-Drehung anwenden,
                   Baseline-JPG ohne EXIF, PNG -> JPG, Transparenz -> schwarz)
  • Umbenennen    (fortlaufend 1.jpg, 2.jpg, 3.jpg … – kollisionssicher)
  • Fernseher     (zusätzlich 4K-Version 3840x2160 im Unterordner tv/ –
                   wird vom Display per DLNA an den Fernseher geschickt)

Voraussetzungen (Debian / Ubuntu / Raspberry Pi OS / Mint):
    sudo apt install python3-tk python3-pil
  (alternativ: pip install pillow)

Start:
    python3 esp32_bildtool.py            -> Ordner des Skripts
    python3 esp32_bildtool.py /pfad/ordner
"""

import os
import re
import sys
import queue
import threading
import subprocess
import tkinter as tk
from tkinter import ttk, filedialog, messagebox

try:
    from PIL import Image, ImageOps, ImageFilter, ImageEnhance
except ImportError:
    _r = tk.Tk()
    _r.withdraw()
    messagebox.showerror(
        "Pillow fehlt",
        "Das Python-Modul 'Pillow' ist nicht installiert.\n\n"
        "Installieren mit:\n  sudo apt install python3-pil\n"
        "oder:\n  pip install pillow",
    )
    sys.exit(1)

# ------------------------------------------------------------------
# Einstellungen
# ------------------------------------------------------------------
DISPLAY_W, DISPLAY_H = 800, 480
TV_W, TV_H = 3840, 2160                 # 4K-Version fuer den Fernseher (Unterordner tv/, DLNA)
TV_SUBDIR = "tv"
EXTS = (".jpg", ".jpeg", ".png")
OUT_SUBDIR = "esp32_800x480"
TMP_PREFIX = "__esp32tmp_"
LANCZOS = getattr(Image, "Resampling", Image).LANCZOS

BLURS = {"leicht": 1, "mittel": 2, "stark": 3}   # Hintergrund-Unschaerfe (wie am Display)

MODES = {
    "Ganzes Bild + unscharfer Hintergrund – nichts abgeschnitten (empfohlen)": "blur",
    "Zuschneiden – mittig, füllt das Display": "crop",
    "Ganzes Bild – mit schwarzem Rand": "pad",
}


# ------------------------------------------------------------------
# Bildfunktionen
# ------------------------------------------------------------------
def natural_key(name):
    """Sortiert 2.jpg vor 10.jpg."""
    return [int(t) if t.isdigit() else t.lower() for t in re.split(r"(\d+)", name)]


def list_images(folder):
    try:
        names = os.listdir(folder)
    except OSError:
        return []
    files = [
        n for n in names
        if n.lower().endswith(EXTS)
        and not n.startswith(TMP_PREFIX)
        and os.path.isfile(os.path.join(folder, n))
    ]
    return sorted(files, key=natural_key)


def analyze(path):
    info = {"w": 0, "h": 0, "fmt": "?", "prog": False, "orient": None,
            "mode": "?", "kb": round(os.path.getsize(path) / 1024, 1), "problems": []}
    try:
        with Image.open(path) as im:
            info["w"], info["h"] = im.size
            info["fmt"] = im.format or "?"
            info["prog"] = bool(im.info.get("progressive") or im.info.get("progression"))
            info["mode"] = im.mode
            try:
                info["orient"] = im.getexif().get(0x0112)
            except Exception:
                info["orient"] = None
    except Exception:
        info["problems"].append("nicht lesbar")
        return info

    p = info["problems"]
    if info["w"] > DISPLAY_W or info["h"] > DISPLAY_H:
        p.append("zu groß")
    elif (info["w"], info["h"]) != (DISPLAY_W, DISPLAY_H):
        p.append("nicht bildschirmfüllend")
    if info["fmt"] != "JPEG":
        p.append(info["fmt"])
    if info["prog"]:
        p.append("progressive")
    if info["orient"] not in (None, 1):
        p.append(f"EXIF-Drehung {info['orient']}")
    if info["mode"] not in ("RGB", "L"):
        p.append(f"Farbmodus {info['mode']}")
    return info


def convert_image(src, dst, mode, quality, as_jpeg, W=DISPLAY_W, H=DISPLAY_H, blur=2):
    """Bringt ein Bild auf Display-Größe (oder TV-Größe) und speichert es ESP32-tauglich."""
    with Image.open(src) as im:
        im = ImageOps.exif_transpose(im)          # EXIF-Drehung anwenden

        # Transparenz auf schwarzen Hintergrund legen, sonst RGB
        if im.mode in ("RGBA", "LA") or (im.mode == "P" and "transparency" in im.info):
            im = im.convert("RGBA")
            bg = Image.new("RGB", im.size, (0, 0, 0))
            bg.paste(im, mask=im.getchannel("A"))
            im = bg
        else:
            im = im.convert("RGB")

        if mode == "crop":
            im = ImageOps.fit(im, (W, H), LANCZOS)
        else:
            # immer auf die maximale Groesse bringen (verkleinern UND vergroessern)
            scale = min(W / im.width, H / im.height)
            if scale != 1:
                nw = max(1, round(im.width * scale))
                nh = max(1, round(im.height * scale))
                im = im.resize((nw, nh), LANCZOS)
            if mode in ("pad", "blur"):
                canvas = Image.new("RGB", (W, H), (0, 0, 0))
                if mode == "blur" and (im.width < W or im.height < H):
                    # Hintergrund: dasselbe Bild bildschirmfuellend, weich + abgedunkelt
                    # Staerke: 1 = leicht, 2 = mittel, 3 = stark
                    div = {1: 6, 2: 10, 3: 16}.get(blur, 10)
                    rad = {1: 260, 2: 130, 3: 45}.get(blur, 130)
                    bg = ImageOps.fit(im, (max(1, W // div), max(1, H // div)), LANCZOS)
                    bg = bg.filter(ImageFilter.GaussianBlur(1.5 if blur == 1 else 2.5)).resize((W, H), Image.BICUBIC)
                    canvas = ImageEnhance.Brightness(bg.filter(ImageFilter.GaussianBlur(max(3, W // rad)))).enhance(0.55)
                canvas.paste(im, ((W - im.width) // 2, (H - im.height) // 2))
                im = canvas

        # Ohne exif/icc speichern -> Metadaten sind weg; Baseline (nicht progressive)
        if as_jpeg:
            im.save(dst, "JPEG", quality=quality, progressive=False,
                    optimize=False, subsampling=2)
        else:
            im.save(dst, "PNG")
        return im.size


# ------------------------------------------------------------------
# GUI
# ------------------------------------------------------------------
class App(tk.Tk):
    def __init__(self, start_folder):
        super().__init__()
        self.title("ESP32 Bild-Tool – 800x480 (ESP32-8048S070)")
        self.geometry("1020x740")
        self.minsize(860, 580)

        self.q = queue.Queue()
        self.busy = False
        self.last_out = None

        self.folder = tk.StringVar(value=start_folder)
        self.mode = tk.StringVar(value=list(MODES)[0])
        self.quality = tk.StringVar(value="90")
        self.rename = tk.BooleanVar(value=True)
        self.png2jpg = tk.BooleanVar(value=True)
        self.overwrite = tk.BooleanVar(value=False)
        self.clear_out = tk.BooleanVar(value=True)
        self.tv4k = tk.BooleanVar(value=True)
        self.blur = tk.StringVar(value="mittel")

        self._build()
        self.after(100, self._poll)
        self.analyze_folder(self.folder.get())

    # ---------- Aufbau ----------
    def _build(self):
        top = ttk.Frame(self, padding=8)
        top.pack(side="top", fill="x")
        ttk.Label(top, text="Bildordner:").pack(side="left")
        ttk.Entry(top, textvariable=self.folder).pack(side="left", fill="x", expand=True, padx=6)
        ttk.Button(top, text="Durchsuchen…", command=self.browse).pack(side="left")
        ttk.Button(top, text="Analysieren",
                   command=lambda: self.analyze_folder(self.folder.get())).pack(side="left", padx=(6, 0))

        self.view_label = ttk.Label(self, text="", padding=(8, 0))
        self.view_label.pack(side="top", anchor="w")

        # --- unten: Log ---
        logf = ttk.Frame(self, padding=(8, 0, 8, 8))
        logf.pack(side="bottom", fill="x")
        self.log_txt = tk.Text(logf, height=9, wrap="none", font=("monospace", 9))
        lsb = ttk.Scrollbar(logf, command=self.log_txt.yview)
        self.log_txt.configure(yscrollcommand=lsb.set)
        self.log_txt.pack(side="left", fill="both", expand=True)
        lsb.pack(side="right", fill="y")

        # --- Buttons + Fortschritt ---
        bf = ttk.Frame(self, padding=8)
        bf.pack(side="bottom", fill="x")
        self.btn_run = ttk.Button(bf, text="▶  Für Display aufbereiten", command=self.run_process)
        self.btn_run.pack(side="left")
        self.btn_ren = ttk.Button(bf, text="Nur umbenennen (1, 2, 3 …)", command=self.run_rename)
        self.btn_ren.pack(side="left", padx=6)
        ttk.Button(bf, text="Ausgabeordner öffnen", command=self.open_out).pack(side="left")
        self.pbar = ttk.Progressbar(bf, mode="determinate")
        self.pbar.pack(side="left", fill="x", expand=True, padx=(10, 0))

        # --- Optionen ---
        of = ttk.LabelFrame(self, text="Optionen", padding=8)
        of.pack(side="bottom", fill="x", padx=8)
        ttk.Label(of, text="Modus:").grid(row=0, column=0, sticky="w")
        ttk.Combobox(of, textvariable=self.mode, values=list(MODES), state="readonly",
                     width=48).grid(row=0, column=1, columnspan=2, sticky="w", padx=6)
        ttk.Label(of, text="JPG-Qualität:").grid(row=0, column=3, sticky="e", padx=(16, 4))
        ttk.Spinbox(of, from_=50, to=100, textvariable=self.quality, width=5).grid(row=0, column=4, sticky="w")

        ttk.Checkbutton(of, text="Fortlaufend umbenennen (1.jpg, 2.jpg …)",
                        variable=self.rename).grid(row=1, column=0, columnspan=2, sticky="w", pady=(6, 0))
        ttk.Checkbutton(of, text="PNG in JPG umwandeln",
                        variable=self.png2jpg).grid(row=1, column=2, sticky="w", pady=(6, 0))
        ttk.Checkbutton(of, text=f"Ausgabe in Unterordner „{OUT_SUBDIR}“ vorher leeren",
                        variable=self.clear_out).grid(row=2, column=0, columnspan=2, sticky="w")
        ttk.Checkbutton(of, text="Originale überschreiben (kein Unterordner)",
                        variable=self.overwrite).grid(row=2, column=2, columnspan=3, sticky="w")
        ttk.Checkbutton(of, text=f"📺 Zusätzlich 4K-Version für den Fernseher ({TV_W}x{TV_H}, Unterordner „{TV_SUBDIR}“)",
                        variable=self.tv4k).grid(row=3, column=0, columnspan=5, sticky="w")
        ttk.Label(of, text="Hintergrund-Unschärfe:").grid(row=4, column=0, sticky="w", pady=(6, 0))
        ttk.Combobox(of, textvariable=self.blur, values=list(BLURS), state="readonly",
                     width=10).grid(row=4, column=1, sticky="w", padx=6, pady=(6, 0))

        # --- Tabelle (füllt den Rest) ---
        tf = ttk.Frame(self, padding=(8, 4))
        tf.pack(side="top", fill="both", expand=True)
        cols = [("datei", "Datei", 260), ("groesse", "Größe", 90), ("format", "Format", 70),
                ("prog", "Progressive", 85), ("modus", "Farbmodus", 80),
                ("orient", "EXIF-Orient.", 85), ("kb", "KB", 70), ("status", "Status", 220)]
        self.tree = ttk.Treeview(tf, columns=[c[0] for c in cols], show="headings")
        for key, title, w in cols:
            self.tree.heading(key, text=title)
            self.tree.column(key, width=w, anchor="w" if key in ("datei", "status") else "center")
        tsb = ttk.Scrollbar(tf, command=self.tree.yview)
        self.tree.configure(yscrollcommand=tsb.set)
        self.tree.pack(side="left", fill="both", expand=True)
        tsb.pack(side="right", fill="y")
        self.tree.tag_configure("ok", foreground="#1a7f37")
        self.tree.tag_configure("bad", foreground="#c62828")

    # ---------- Hilfen ----------
    def log(self, text):
        self.log_txt.insert("end", text + "\n")
        self.log_txt.see("end")

    def set_busy(self, busy):
        self.busy = busy
        state = "disabled" if busy else "normal"
        self.btn_run.configure(state=state)
        self.btn_ren.configure(state=state)
        self.configure(cursor="watch" if busy else "")

    def browse(self):
        d = filedialog.askdirectory(initialdir=self.folder.get() or os.getcwd())
        if d:
            self.folder.set(d)
            self.analyze_folder(d)

    def valid_folder(self):
        f = self.folder.get().strip()
        if not os.path.isdir(f):
            messagebox.showwarning("Ordner", "Bitte einen gültigen Bildordner wählen.")
            return None
        return f

    def analyze_folder(self, folder):
        self.tree.delete(*self.tree.get_children())
        if not os.path.isdir(folder):
            self.view_label.configure(text="Kein gültiger Ordner gewählt.")
            return
        files = list_images(folder)
        ok = 0
        for name in files:
            i = analyze(os.path.join(folder, name))
            good = not i["problems"]
            ok += good
            self.tree.insert("", "end", tags=("ok" if good else "bad",), values=(
                name, f"{i['w']}x{i['h']}", i["fmt"], "ja" if i["prog"] else "nein",
                i["mode"], i["orient"] if i["orient"] is not None else "–", i["kb"],
                "✔ ESP32-tauglich" if good else "✘ " + ", ".join(i["problems"])))
        self.view_label.configure(
            text=f"Ansicht: {folder}   —   {len(files)} Bilder, {ok} ESP32-tauglich")

    def open_out(self):
        base = self.folder.get().strip()
        path = self.last_out or os.path.join(base, OUT_SUBDIR)
        if not os.path.isdir(path):
            path = base
        if not os.path.isdir(path):
            return
        try:
            if sys.platform.startswith("win"):
                os.startfile(path)
            elif sys.platform == "darwin":
                subprocess.Popen(["open", path])
            else:
                subprocess.Popen(["xdg-open", path])
        except Exception as e:
            messagebox.showerror("Fehler", str(e))

    # ---------- Aufbereiten ----------
    def run_process(self):
        if self.busy:
            return
        folder = self.valid_folder()
        if not folder:
            return
        if not list_images(folder):
            messagebox.showinfo("Keine Bilder", "Im Ordner sind keine JPG/JPEG/PNG-Dateien.")
            return
        try:
            quality = max(50, min(100, int(self.quality.get())))
        except ValueError:
            quality = 90
        opts = dict(mode=MODES[self.mode.get()], quality=quality, rename=self.rename.get(),
                    png2jpg=self.png2jpg.get(),
                    overwrite=self.overwrite.get(), clear_out=self.clear_out.get(),
                    tv4k=self.tv4k.get(), blur=BLURS.get(self.blur.get(), 2))
        if opts["overwrite"] and not messagebox.askyesno(
                "Originale überschreiben?",
                "Die Originalbilder werden ersetzt und können nicht wiederhergestellt werden.\n\nFortfahren?"):
            return
        self.set_busy(True)
        self.log_txt.delete("1.0", "end")
        threading.Thread(target=self._worker, args=(folder, opts), daemon=True).start()

    def _worker(self, folder, o):
        put = self.q.put
        files = list_images(folder)
        outdir = folder if o["overwrite"] else os.path.join(folder, OUT_SUBDIR)
        tvdir = os.path.join(outdir, TV_SUBDIR)
        try:
            os.makedirs(outdir, exist_ok=True)
            if o["tv4k"]:
                os.makedirs(tvdir, exist_ok=True)
            if not o["overwrite"] and o["clear_out"]:
                for n in list_images(outdir):
                    os.remove(os.path.join(outdir, n))
                for n in list_images(tvdir):
                    os.remove(os.path.join(tvdir, n))
                put(("log", f"Ausgabeordner geleert: {outdir}"))
        except OSError as e:
            put(("log", f"FEHLER Ausgabeordner: {e}"))
            put(("done", None))
            return

        put(("log", f"Verarbeite {len(files)} Bilder → {outdir}"))
        done, used = [], set()
        for i, name in enumerate(files, 1):
            src = os.path.join(folder, name)
            stem, ext = os.path.splitext(name)
            as_jpeg = ext.lower() != ".png" or o["png2jpg"]
            out_ext = ".jpg" if as_jpeg else ".png"
            final = f"{i}{out_ext}" if o["rename"] else stem + out_ext
            base, n = os.path.splitext(final)[0], 2
            while final.lower() in used:
                final = f"{base}_{n}{out_ext}"
                n += 1
            used.add(final.lower())
            tmp = os.path.join(outdir, f"{TMP_PREFIX}{i}{out_ext}")
            try:
                w, h = convert_image(src, tmp, o["mode"], o["quality"], as_jpeg, blur=o["blur"])
                done.append((tmp, final, src))
                tvinfo = ""
                if o["tv4k"]:
                    # 4K-Version fuer den Fernseher: ganzes Bild + unscharfer Hintergrund, gleicher Name
                    tvname = os.path.splitext(final)[0] + ".jpg"
                    convert_image(src, os.path.join(tvdir, tvname), "blur", 92, True, TV_W, TV_H, o["blur"])
                    tvinfo = f"  + {TV_SUBDIR}/{tvname} ({TV_W}x{TV_H})"
                put(("log", f"OK      {name}  →  {final}  ({w}x{h}){tvinfo}"))
            except Exception as e:
                put(("log", f"FEHLER  {name}: {e}"))
            put(("progress", i, len(files)))

        # Abschluss: erst Originale entfernen (bei Überschreiben), dann Temp-Dateien umbenennen
        try:
            if o["overwrite"]:
                for _, _, src in done:
                    os.remove(src)
            for tmp, final, _ in done:
                target = os.path.join(outdir, final)
                if o["overwrite"] and os.path.exists(target):
                    b, e = os.path.splitext(target)
                    os.replace(target, f"{b}_alt{e}")
                    put(("log", f"Hinweis: vorhandene Datei {final} gesichert als {os.path.basename(b)}_alt{e}"))
                os.replace(tmp, target)
        except OSError as e:
            put(("log", f"FEHLER beim Abschluss: {e}"))
        put(("log", f"✅ Fertig: {len(done)} von {len(files)} Bildern aufbereitet."))
        put(("done", outdir))

    # ---------- Nur umbenennen ----------
    def run_rename(self):
        if self.busy:
            return
        folder = self.valid_folder()
        if not folder:
            return
        files = list_images(folder)
        if not files:
            messagebox.showinfo("Keine Bilder", "Im Ordner sind keine JPG/JPEG/PNG-Dateien.")
            return
        if not messagebox.askyesno(
                "Umbenennen",
                f"{len(files)} Bilder in\n{folder}\nwerden in 1, 2, 3 … umbenannt "
                "(Reihenfolge: natürlich sortiert).\n\nFortfahren?"):
            return
        self.log_txt.delete("1.0", "end")
        moved = []
        try:
            for i, name in enumerate(files, 1):
                ext = os.path.splitext(name)[1].lower()
                tmp = f"{TMP_PREFIX}{i}{ext}"
                os.rename(os.path.join(folder, name), os.path.join(folder, tmp))
                moved.append((tmp, f"{i}{ext}", name))
            for tmp, final, orig in moved:
                os.replace(os.path.join(folder, tmp), os.path.join(folder, final))
                self.log(f"Umbenannt: {orig}  →  {final}")
            self.log(f"✅ Fertig! {len(moved)} Dateien umbenannt.")
        except OSError as e:
            self.log(f"FEHLER: {e}")
        self.analyze_folder(folder)

    # ---------- Queue ----------
    def _poll(self):
        try:
            while True:
                msg = self.q.get_nowait()
                if msg[0] == "log":
                    self.log(msg[1])
                elif msg[0] == "progress":
                    self.pbar.configure(maximum=msg[2], value=msg[1])
                elif msg[0] == "done":
                    self.set_busy(False)
                    if msg[1]:
                        self.last_out = msg[1]
                        self.analyze_folder(msg[1])
        except queue.Empty:
            pass
        self.after(100, self._poll)


def main():
    if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]):
        start = os.path.abspath(sys.argv[1])
    elif getattr(sys, "frozen", False):
        start = os.path.dirname(sys.executable)
    else:
        start = os.path.dirname(os.path.abspath(__file__))
    App(start).mainloop()


if __name__ == "__main__":
    main()
)PCTOOL";

static const char PCTOOL_SRV_CMD[] PROGMEM = R"PCTOOL(<# : Batch-Teil - startet den PowerShell-Teil dieser Datei
@echo off
setlocal
set "BILDSERVER_SELF=%~f0"
set "BILDSERVER_DIR=%~1"
set "BILDSERVER_PORT=%~2"
title ESP32 Bildserver
powershell -NoProfile -ExecutionPolicy Bypass -Command "Invoke-Expression ([System.IO.File]::ReadAllText($env:BILDSERVER_SELF, [System.Text.Encoding]::UTF8))"
endlocal
pause
goto :eof
#>
# ======================================================================
#  ESP32 Bildserver (Windows)  -  fuer die Sunton-Slideshow (ESP32-8048S070)
#  Alles in einer Datei, keine Installation noetig (PowerShell + .NET).
#
#  Doppelklick: der Ordner, in dem diese Datei liegt, ist das
#  HAUPTVERZEICHNIS des Servers (Port 8080). Steht im Display-Setup unter
#  "Pfad" z. B. "bilder", liegen die Bilder in <Ordner>\bilder\.
#  Anderer Ordner: Ordner per Drag & Drop auf diese Datei ziehen.
#  Anderer Port:   Bildserver.cmd "C:\Bilder" 8090
#
#  • liefert Bilder wie bisher:   http://PC-IP:8080/[Pfad/]1.jpg, 2.jpg ...
#  • nimmt fertige Bilder vom Webinterface an ("Bilder vorbereiten")
#  • "Alles loeschen" im Webinterface: loescht alle .jpg/.png im Bildordner
#  Beim ersten Start fragt die Windows-Firewall: "Private Netzwerke" erlauben.
#  Beenden: Fenster schliessen.
# ======================================================================

$ErrorActionPreference = 'Stop'
$App = 'esp32-bildserver'
$MaxUpload = 20MB

$Port = 8080
if ($env:BILDSERVER_PORT -match '^\d+$') { $Port = [int]$env:BILDSERVER_PORT }
$Root = Split-Path -Parent $env:BILDSERVER_SELF
if ($env:BILDSERVER_DIR -and (Test-Path -LiteralPath $env:BILDSERVER_DIR -PathType Container)) { $Root = $env:BILDSERVER_DIR }
$Sep = [System.IO.Path]::DirectorySeparatorChar
$RootFull = [System.IO.Path]::GetFullPath($Root).TrimEnd($Sep)

$Types = @{ '.jpg' = 'image/jpeg'; '.jpeg' = 'image/jpeg'; '.png' = 'image/png'; '.gif' = 'image/gif'
            '.bmp' = 'image/bmp'; '.txt' = 'text/plain; charset=utf-8'; '.htm' = 'text/html'; '.html' = 'text/html' }

function Write-Log([string]$t) { Write-Host ("[{0}] {1}" -f (Get-Date -Format 'HH:mm:ss'), $t) }

# Pfad aus der Anfrage -> absoluter Pfad innerhalb des Hauptverzeichnisses (sonst $null)
function Resolve-Safe([string]$rel) {
    $rel = $rel.Replace('\', '/').Trim('/')
    foreach ($p in $rel.Split('/')) { if ($p -eq '..') { return $null } }
    if ($rel.Contains(':')) { return $null }
    if ($rel -eq '') { return $RootFull }
    $full = [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($RootFull, $rel.Replace('/', $Sep))).TrimEnd($Sep)
    if ($full -ne $RootFull -and -not $full.StartsWith($RootFull + $Sep, [System.StringComparison]::OrdinalIgnoreCase)) { return $null }
    return $full
}

function Get-Query([string]$qs) {
    $q = @{}
    foreach ($kv in $qs.Split('&')) {
        if (-not $kv) { continue }
        $i = $kv.IndexOf('=')
        if ($i -lt 0) { $q[[Uri]::UnescapeDataString($kv.Replace('+', ' '))] = '' }
        else { $q[[Uri]::UnescapeDataString($kv.Substring(0, $i).Replace('+', ' '))] = [Uri]::UnescapeDataString($kv.Substring($i + 1).Replace('+', ' ')) }
    }
    return $q
}

function Send-Head($stream, [int]$code, [string]$ctype, [long]$len) {
    $reason = switch ($code) { 200 {'OK'} 204 {'No Content'} 400 {'Bad Request'} 403 {'Forbidden'} 404 {'Not Found'}
                               405 {'Method Not Allowed'} 413 {'Payload Too Large'} default {'Error'} }
    $h = "HTTP/1.1 $code $reason`r`n" +
         "Content-Type: $ctype`r`n" +
         "Content-Length: $len`r`n" +
         "Access-Control-Allow-Origin: *`r`n" +
         "Access-Control-Allow-Methods: GET, HEAD, POST, OPTIONS`r`n" +
         "Access-Control-Allow-Headers: Content-Type`r`n" +
         "Access-Control-Allow-Private-Network: true`r`n" +
         "Cache-Control: no-cache`r`n" +
         "Server: ESP32-Bildserver/1`r`n" +
         "Connection: close`r`n`r`n"
    $b = [System.Text.Encoding]::ASCII.GetBytes($h)
    $stream.Write($b, 0, $b.Length)
}

function Send-Text($stream, [int]$code, [string]$text, [string]$ctype = 'text/plain; charset=utf-8', [bool]$head = $false) {
    $b = [System.Text.Encoding]::UTF8.GetBytes($text)
    Send-Head $stream $code $ctype $b.Length
    if (-not $head) { $stream.Write($b, 0, $b.Length) }
}

function ConvertTo-JsonString([string]$s) {
    $sb = New-Object System.Text.StringBuilder
    [void]$sb.Append('"')
    foreach ($c in $s.ToCharArray()) {
        switch ($c) {
            '"'  { [void]$sb.Append('\"') }
            '\'  { [void]$sb.Append('\\') }
            default { if ([int]$c -lt 32) { [void]$sb.AppendFormat('\u{0:x4}', [int]$c) } else { [void]$sb.Append($c) } }
        }
    }
    [void]$sb.Append('"')
    return $sb.ToString()
}

function Invoke-Request($client) {
    $client.ReceiveTimeout = 15000
    $client.SendTimeout = 30000
    $s = $client.GetStream()
    $remote = $client.Client.RemoteEndPoint.Address.ToString()

    # ---- Kopfzeilen lesen ----
    $ms = New-Object System.IO.MemoryStream
    $buf = New-Object byte[] 65536
    $headerEnd = -1
    while ($headerEnd -lt 0) {
        $n = $s.Read($buf, 0, $buf.Length)
        if ($n -le 0) { return }
        $ms.Write($buf, 0, $n)
        $txt = [System.Text.Encoding]::ASCII.GetString($ms.GetBuffer(), 0, [int]$ms.Length)
        $headerEnd = $txt.IndexOf("`r`n`r`n")
        if ($headerEnd -lt 0 -and $ms.Length -gt 65536) { return }
    }
    $lines = $txt.Substring(0, $headerEnd).Split("`n")
    $req = $lines[0].Trim().Split(' ')
    if ($req.Count -lt 2) { return }
    $method = $req[0].ToUpper()
    $target = $req[1]
    $hdr = @{}
    for ($i = 1; $i -lt $lines.Count; $i++) {
        $l = $lines[$i].Trim(); $c = $l.IndexOf(':')
        if ($c -gt 0) { $hdr[$l.Substring(0, $c).Trim().ToLower()] = $l.Substring($c + 1).Trim() }
    }
    $qi = $target.IndexOf('?')
    $path = if ($qi -ge 0) { $target.Substring(0, $qi) } else { $target }
    $q = if ($qi -ge 0) { Get-Query $target.Substring($qi + 1) } else { @{} }
    $path = [Uri]::UnescapeDataString($path)

    # ---- Inhalt (nur POST) ----
    $body = $null
    [long]$cl = 0
    if ($hdr.ContainsKey('content-length')) { [void][long]::TryParse($hdr['content-length'], [ref]$cl) }
    if ($method -eq 'POST') {
        if ($cl -gt $MaxUpload) { Send-Text $s 413 'Datei zu gross'; Write-Log "$remote POST $path 413"; return }
        $body = New-Object byte[] $cl
        $have = [int]$ms.Length - ($headerEnd + 4)
        if ($have -gt $cl) { $have = [int]$cl }
        if ($have -gt 0) { [Array]::Copy($ms.GetBuffer(), $headerEnd + 4, $body, 0, $have) }
        while ($have -lt $cl) {
            $n = $s.Read($body, $have, [int]$cl - $have)
            if ($n -le 0) { return }
            $have += $n
        }
    }

    # ---- Antworten ----
    if ($method -eq 'OPTIONS') { Send-Head $s 204 'text/plain' 0; return }

    if ($path -eq '/api/info') {
        Send-Text $s 200 ('{"app":"' + $App + '","version":1,"readonly":false,"root":' + (ConvertTo-JsonString (Split-Path -Leaf $RootFull)) + '}') 'application/json; charset=utf-8'
        return
    }
    if ($path -eq '/api/list') {
        $d = Resolve-Safe ([string]$q['dir'])
        if (-not $d -or -not (Test-Path -LiteralPath $d -PathType Container)) {
            Send-Text $s 200 '{"error":"Ordner nicht gefunden","entries":[]}' 'application/json; charset=utf-8'; return
        }
        $parts = foreach ($e in (Get-ChildItem -LiteralPath $d -Force)) {
            $isDir = $e.PSIsContainer
            '{"n":' + (ConvertTo-JsonString $e.Name) + ',"d":' + $(if ($isDir) { 1 } else { 0 }) + ',"s":' + $(if ($isDir) { 0 } else { $e.Length }) + '}'
        }
        Send-Text $s 200 ('{"dir":' + (ConvertTo-JsonString ([string]$q['dir'])) + ',"entries":[' + (@($parts) -join ',') + ']}') 'application/json; charset=utf-8'
        return
    }
    if ($path -eq '/api/upload' -and $method -eq 'POST') {
        $d = Resolve-Safe ([string]$q['dir'])
        $name = [string]$q['name']
        if (-not $d -or $name -notmatch '^[A-Za-z0-9_\-]+\.jpg$') { Send-Text $s 400 'Ungueltiger Name'; return }
        if ($body.Length -lt 100 -or $body[0] -ne 0xFF -or $body[1] -ne 0xD8) { Send-Text $s 400 'Keine JPG-Datei'; return }
        try {
            [void][System.IO.Directory]::CreateDirectory($d)
            $tmp = Join-Path $d ('.upload_' + $name)
            [System.IO.File]::WriteAllBytes($tmp, $body)
            $dst = Join-Path $d $name
            if (Test-Path -LiteralPath $dst) { Remove-Item -LiteralPath $dst -Force }
            Move-Item -LiteralPath $tmp -Destination $dst -Force
        } catch { Send-Text $s 500 ('Schreibfehler: ' + $_.Exception.Message); return }
        Send-Text $s 200 'OK'
        Write-Log "$remote Upload $($q['dir'])/$name ($([math]::Round($body.Length / 1KB)) KB)"
        return
    }
    if ($path -eq '/api/delete' -and $method -eq 'POST') {
        $p = Resolve-Safe ([string]$q['path'])
        if (-not $p -or $p -eq $RootFull -or $p -notmatch '\.(jpe?g|png)$' -or -not (Test-Path -LiteralPath $p -PathType Leaf)) {
            Send-Text $s 200 'Nicht gefunden'; return
        }
        Remove-Item -LiteralPath $p -Force
        Send-Text $s 200 'OK'
        Write-Log "$remote Geloescht $($q['path'])"
        return
    }
    if ($path -eq '/api/clear' -and $method -eq 'POST') {
        # Alle Bilder (.jpg/.jpeg/.png) im Ordner loeschen - Unterordner und andere Dateien bleiben
        $d = Resolve-Safe ([string]$q['dir'])
        $n = 0
        if ($d -and (Test-Path -LiteralPath $d -PathType Container)) {
            foreach ($e in (Get-ChildItem -LiteralPath $d -File -Force)) {
                if ($e.Extension -match '^\.(jpe?g|png)$') {
                    try { Remove-Item -LiteralPath $e.FullName -Force; $n++ } catch {}
                }
            }
        }
        Send-Text $s 200 "OK $n"
        Write-Log "$remote ALLES LOESCHEN: $n Bilder in $($q['dir']) geloescht"
        return
    }
    if ($path -eq '/api/mkdir' -and $method -eq 'POST') {
        $p = Resolve-Safe ([string]$q['path'])
        if (-not $p -or $p -eq $RootFull) { Send-Text $s 400 'Ungueltiger Ordner'; return }
        [void][System.IO.Directory]::CreateDirectory($p)
        Send-Text $s 200 'OK'
        return
    }

    # ---- Dateien ausliefern (GET/HEAD) – wie ein normaler Bilder-Server ----
    if ($method -ne 'GET' -and $method -ne 'HEAD') { Send-Text $s 405 'Nicht erlaubt'; return }
    $f = Resolve-Safe $path
    if (-not $f -or -not (Test-Path -LiteralPath $f -PathType Leaf)) {
        Send-Text $s 404 'Nicht gefunden' 'text/plain; charset=utf-8' ($method -eq 'HEAD')
        Write-Log "$remote $method $path 404"
        return
    }
    $ext = [System.IO.Path]::GetExtension($f).ToLower()
    $ctype = if ($Types.ContainsKey($ext)) { $Types[$ext] } else { 'application/octet-stream' }
    $fs = [System.IO.File]::Open($f, 'Open', 'Read', 'ReadWrite')
    try {
        Send-Head $s 200 $ctype $fs.Length
        if ($method -eq 'GET') { $fs.CopyTo($s, 65536) }
    } finally { $fs.Dispose() }
    Write-Log "$remote $method $path 200"
}

# ---------------------------------------------------------------------
# Start
# ---------------------------------------------------------------------
$listener = New-Object System.Net.Sockets.TcpListener([System.Net.IPAddress]::Any, $Port)
try { $listener.Start() } catch {
    Write-Host "Port $Port ist nicht verfuegbar - laeuft schon ein anderer Server?" -ForegroundColor Red
    Write-Host $_.Exception.Message
    return
}

Write-Host ('=' * 62) -ForegroundColor Green
Write-Host ' ESP32 Bildserver  -  Fenster schliessen zum Beenden' -ForegroundColor Green
Write-Host ('=' * 62) -ForegroundColor Green
Write-Host " Ordner : $RootFull"
Write-Host " Port   : $Port"
$ips = @([System.Net.Dns]::GetHostAddresses([System.Net.Dns]::GetHostName()) |
         Where-Object { $_.AddressFamily -eq 'InterNetwork' -and -not $_.ToString().StartsWith('127.') })
if ($ips.Count -eq 0) { $ips = @('<PC-IP>') }
foreach ($ip in $ips) { Write-Host " Im Display-Setup eintragen:  Server-IP $ip  Port $Port" -ForegroundColor Cyan }
Write-Host ('-' * 62)

try {
    while ($true) {
        if (-not $listener.Pending()) { Start-Sleep -Milliseconds 15; continue }
        $client = $listener.AcceptTcpClient()
        try { Invoke-Request $client }
        catch { Write-Log ("Fehler: " + $_.Exception.Message) }
        finally { $client.Close() }
    }
} finally { $listener.Stop() }
)PCTOOL";

static const char PCTOOL_SRV_PY[] PROGMEM = R"PCTOOL(#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ESP32 Bildserver  –  für die Sunton-Slideshow (ESP32-8048S070)
==================================================================
Ersetzt den bisherigen einfachen Bilder-Server und kann zusätzlich
Bilder vom Webinterface des Displays annehmen („Bilder vorbereiten“).

  • liefert Bilder wie bisher:   http://PC-IP:8080/[Pfad/]1.jpg, 2.jpg …
  • nimmt fertige Bilder an:     POST /api/upload?dir=/pfad&name=12.jpg
  • listet / löscht / legt an:   /api/list, /api/delete, /api/mkdir
  • „Alles löschen“:             /api/clear?dir=/pfad  (alle .jpg/.png im Ordner)
  • nur Python-Standardbibliothek, läuft unter Linux, Windows und macOS

Start:
    python3 bildserver.py                     -> Ordner des Skripts, Port 8080
    python3 bildserver.py /pfad/zum/ordner    -> anderer Bildordner
    python3 bildserver.py /pfad --port 8090   -> anderer Port

Der Ordner ist das HAUPTVERZEICHNIS des Servers. Steht im Display-Setup
unter „Pfad“ z. B. „bilder“, liegen die Bilder in <Ordner>/bilder/.

Hinweis: Jeder im Heimnetz kann über das Webinterface Bilder (nur .jpg)
in diesen Ordner schreiben und löschen. Mit --readonly ist das aus.
"""

import argparse
import json
import os
import re
import socket
import sys
import time
import urllib.parse
from functools import partial
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler

APP = "esp32-bildserver"
VERSION = 1
MAX_UPLOAD = 20 * 1024 * 1024
NAME_OK = re.compile(r"^[A-Za-z0-9_\-]+\.jpg$", re.I)
DEL_OK = re.compile(r"\.(jpe?g|png)$", re.I)


def safe_path(root, rel):
    """Pfad aus der Anfrage -> absoluter Pfad innerhalb von root (sonst None)."""
    rel = (rel or "").replace("\\", "/").strip("/")
    if any(p in ("..",) for p in rel.split("/")) or ":" in rel:
        return None
    full = os.path.realpath(os.path.join(root, *[p for p in rel.split("/") if p]))
    if full != root and not full.startswith(root + os.sep):
        return None
    return full


class Handler(SimpleHTTPRequestHandler):
    server_version = "ESP32-Bildserver/1"
    root = "."
    readonly = False

    # ---------- gemeinsame Header (CORS: Webinterface liegt auf der Display-IP) ----------
    def end_headers(self):
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, HEAD, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.send_header("Access-Control-Allow-Private-Network", "true")
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

    def log_message(self, fmt, *args):
        sys.stdout.write("[%s] %s  %s\n" % (time.strftime("%H:%M:%S"), self.client_address[0], fmt % args))
        sys.stdout.flush()

    def list_directory(self, path):          # keine Verzeichnisanzeige
        self.send_error(404)
        return None

    def reply(self, code, body, ctype="text/plain; charset=utf-8"):
        data = body.encode("utf-8") if isinstance(body, str) else body
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(data)

    def reply_json(self, obj):
        self.reply(200, json.dumps(obj, ensure_ascii=False), "application/json; charset=utf-8")

    # ---------- Anfragen ----------
    def do_OPTIONS(self):
        self.send_response(204)
        self.send_header("Content-Length", "0")
        self.end_headers()

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        if u.path.startswith("/api/"):
            return self.api_get(u.path, dict(urllib.parse.parse_qsl(u.query)))
        return super().do_GET()

    def do_POST(self):
        u = urllib.parse.urlparse(self.path)
        q = dict(urllib.parse.parse_qsl(u.query))
        length = int(self.headers.get("Content-Length") or 0)
        if length > MAX_UPLOAD:
            return self.reply(413, "Datei zu groß")
        body = self.rfile.read(length) if length else b""
        if self.readonly:
            return self.reply(403, "Server ist schreibgeschützt (--readonly)")
        if u.path == "/api/upload":
            return self.api_upload(q, body)
        if u.path == "/api/delete":
            return self.api_delete(q)
        if u.path == "/api/mkdir":
            return self.api_mkdir(q)
        if u.path == "/api/clear":
            return self.api_clear(q)
        self.reply(404, "Unbekannt")

    # ---------- API ----------
    def api_get(self, path, q):
        if path == "/api/info":
            return self.reply_json({"app": APP, "version": VERSION, "readonly": self.readonly,
                                    "root": os.path.basename(self.root) or self.root})
        if path == "/api/list":
            d = safe_path(self.root, q.get("dir", "/"))
            if not d or not os.path.isdir(d):
                return self.reply_json({"error": "Ordner nicht gefunden", "entries": []})
            entries = []
            for n in sorted(os.listdir(d)):
                p = os.path.join(d, n)
                try:
                    entries.append({"n": n, "d": 1 if os.path.isdir(p) else 0,
                                    "s": 0 if os.path.isdir(p) else os.path.getsize(p)})
                except OSError:
                    pass
            return self.reply_json({"dir": q.get("dir", "/"), "entries": entries})
        self.reply(404, "Unbekannt")

    def api_upload(self, q, body):
        name = q.get("name", "")
        d = safe_path(self.root, q.get("dir", "/"))
        if not d or not NAME_OK.match(name):
            return self.reply(400, "Ungültiger Name")
        if len(body) < 100 or body[:2] != b"\xff\xd8":
            return self.reply(400, "Keine JPG-Datei")
        try:
            os.makedirs(d, exist_ok=True)
            tmp = os.path.join(d, ".upload_" + name)
            with open(tmp, "wb") as f:
                f.write(body)
            os.replace(tmp, os.path.join(d, name))
        except OSError as e:
            return self.reply(500, "Schreibfehler: %s" % e)
        self.reply(200, "OK")

    def api_delete(self, q):
        p = safe_path(self.root, q.get("path", ""))
        if not p or p == self.root or not DEL_OK.search(p) or not os.path.isfile(p):
            return self.reply(200, "Nicht gefunden")
        try:
            os.remove(p)
        except OSError as e:
            return self.reply(500, "Fehler: %s" % e)
        self.reply(200, "OK")

    def api_clear(self, q):
        """Alle Bilder (.jpg/.jpeg/.png) im Ordner loeschen – Unterordner und andere Dateien bleiben."""
        d = safe_path(self.root, q.get("dir", "/"))
        if not d or not os.path.isdir(d):
            return self.reply(200, "OK 0")
        n = 0
        for name in os.listdir(d):
            p = os.path.join(d, name)
            if os.path.isfile(p) and DEL_OK.search(name):
                try:
                    os.remove(p)
                    n += 1
                except OSError:
                    pass
        self.log_message("ALLES LÖSCHEN: %d Bilder in %s gelöscht", n, q.get("dir", "/"))
        self.reply(200, "OK %d" % n)

    def api_mkdir(self, q):
        p = safe_path(self.root, q.get("path", ""))
        if not p or p == self.root:
            return self.reply(400, "Ungültiger Ordner")
        try:
            os.makedirs(p, exist_ok=True)
        except OSError as e:
            return self.reply(500, "Fehler: %s" % e)
        self.reply(200, "OK")


def local_ips():
    ips = set()
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("10.255.255.255", 1))
        ips.add(s.getsockname()[0])
        s.close()
    except OSError:
        pass
    try:
        for i in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
            ips.add(i[4][0])
    except OSError:
        pass
    return sorted(ip for ip in ips if not ip.startswith("127."))


def main():
    here = os.path.dirname(os.path.abspath(sys.executable if getattr(sys, "frozen", False) else __file__))
    ap = argparse.ArgumentParser(description="ESP32 Bildserver (liefert Bilder + nimmt Uploads an)")
    ap.add_argument("ordner", nargs="?", default=here, help="Hauptverzeichnis (Standard: Ordner des Skripts)")
    ap.add_argument("--port", type=int, default=8080, help="Port (Standard 8080)")
    ap.add_argument("--readonly", action="store_true", help="keine Uploads/Löschen erlauben")
    a = ap.parse_args()

    root = os.path.realpath(a.ordner)
    if not os.path.isdir(root):
        sys.exit("Ordner nicht gefunden: %s" % root)
    Handler.root = root
    Handler.readonly = a.readonly
    try:
        srv = ThreadingHTTPServer(("0.0.0.0", a.port), partial(Handler, directory=root))
    except OSError as e:
        sys.exit("Port %d nicht verfügbar (%s). Läuft schon ein anderer Server?" % (a.port, e))

    print("=" * 62)
    print(" ESP32 Bildserver  –  Strg+C beendet")
    print("=" * 62)
    print(" Ordner : %s" % root)
    print(" Port   : %d%s" % (a.port, "   (schreibgeschützt)" if a.readonly else ""))
    for ip in local_ips() or ["<PC-IP>"]:
        print(" Im Display-Setup eintragen:  Server-IP %s  Port %d" % (ip, a.port))
    print("-" * 62)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        print("\nBeendet.")


if __name__ == "__main__":
    main()
)PCTOOL";

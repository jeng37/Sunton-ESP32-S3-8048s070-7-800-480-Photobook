<# : Batch-Teil - startet den PowerShell-Teil dieser Datei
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

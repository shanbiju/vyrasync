<#
.SYNOPSIS
    Starts a local HTTP server for the VYRA Web Studio (no Python or Node required).
.DESCRIPTION
    Serves f:\Vscc\VYRA\webapp on http://localhost:8080/studio.html so Chrome/Edge
    can access Web Audio API and Web Serial API (COM3) in a secure localhost context.
#>
param(
    [int]$Port = 8080,
    [string]$WebRoot = ""
)

if ([string]::IsNullOrWhiteSpace($WebRoot)) {
    $BaseDir = if ($PSScriptRoot) { Split-Path -Parent $PSScriptRoot } else { (Get-Location).Path }
    $Root = Join-Path $BaseDir "webapp"
} else {
    $Root = $WebRoot
}
$Listener = New-Object System.Net.HttpListener
$Prefix = "http://localhost:$Port/"
$Listener.Prefixes.Add($Prefix)
$Listener.Start()

Write-Host "VYRA Web Studio running at ${Prefix}studio.html" -ForegroundColor Cyan
Write-Host "ESP32 Local UI preview at ${Prefix}index.html" -ForegroundColor Magenta
Write-Host "Press Ctrl+C to stop."

try {
    while ($Listener.IsListening) {
        $Context = $Listener.GetContext()
        $RelPath = $Context.Request.Url.AbsolutePath.TrimStart('/')
        if ([string]::IsNullOrWhiteSpace($RelPath)) { $RelPath = "studio.html" }
        $FilePath = Join-Path $Root $RelPath

        if (Test-Path $FilePath -PathType Leaf) {
            $Bytes = [System.IO.File]::ReadAllBytes($FilePath)
            $Ext = [System.IO.Path]::GetExtension($FilePath).ToLower()
            $ContentType = switch ($Ext) {
                ".html" { "text/html; charset=utf-8" }
                ".js"   { "application/javascript; charset=utf-8" }
                ".css"  { "text/css; charset=utf-8" }
                ".json" { "application/json; charset=utf-8" }
                default { "application/octet-stream" }
            }
            $Context.Response.ContentType = $ContentType
            $Context.Response.ContentLength64 = $Bytes.Length
            $Context.Response.OutputStream.Write($Bytes, 0, $Bytes.Length)
        } else {
            $Context.Response.StatusCode = 404
        }
        $Context.Response.OutputStream.Close()
    }
} finally {
    $Listener.Stop()
}

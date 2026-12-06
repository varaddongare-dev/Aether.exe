$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
& g++ -std=c++17 -O2 main.cpp HorrorEngine.cpp MysteryDatabase.cpp SystemOS.cpp -o Aether.build.exe "-Iraylib-6.0_win64_mingw-w64/include" "-Lraylib-6.0_win64_mingw-w64/lib" -lraylib -lopengl32 -lgdi32 -lwinmm -lole32 -mwindows -static
if ($LASTEXITCODE -ne 0) { throw 'Compilation failed; previous Aether.exe preserved.' }
& python package_game.py Aether.build.exe
if ($LASTEXITCODE -ne 0) { throw 'Packaging failed; previous Aether.exe preserved.' }
Move-Item -LiteralPath Aether.build.exe -Destination Aether.exe -Force
Get-Item -LiteralPath Aether.exe | Select-Object Name,Length,LastWriteTime


@echo off
setlocal
cd /d "%~dp0"
:menu
cls
echo FM-1 VIBEWARE: Speech collection - Draft/HOLD
echo 1 VOXFORM - generate default phrase
echo 2 GLOSSOLALIA - generate seeded phrase
echo 3 CHIMERAVOX - regenerate gallery, choose voice
echo 4 SEMANTIC HERALD - regenerate gallery, choose style
echo 5 Original galleries and target evidence
echo Q Quit
choice /c 12345Q /n /m "Select: "
if errorlevel 6 exit /b
if errorlevel 5 (start "" "%~dp0" & goto menu)
if errorlevel 4 goto herald
if errorlevel 3 goto chimera
if errorlevel 2 goto gloss
if errorlevel 1 goto vox
:vox
if not exist generated mkdir generated
pair\voxform.exe --text generated\voxform.wav "hello machine voice" 57 100 0 128 150 190
if errorlevel 1 goto failed
start "" generated\voxform.wav
goto menu
:gloss
if not exist generated mkdir generated
pair\glossolalia.exe --generate generated\glossolalia.wav 12345 16 128 52 80 180 35 165
if errorlevel 1 goto failed
start "" generated\glossolalia.wav
goto menu
:chimera
if not exist generated mkdir generated
population\population.exe generated > generated\population-receipt.txt
if errorlevel 1 goto failed
echo Choose 0-3 (identity/excitation specimens)
choice /c 0123 /n /m "Voice: "
set /a k=%errorlevel%-1
start "" generated\chimera-%k%.wav
goto menu
:herald
if not exist generated mkdir generated
population\population.exe generated > generated\population-receipt.txt
if errorlevel 1 goto failed
echo 0 Spoken   1 Sung   2 Rhythmic   3 Whisper   4 Abstract
choice /c 01234 /n /m "Style: "
set /a k=%errorlevel%-1
start "" generated\herald-%k%.wav
goto menu
:failed
echo Native generator failed. Review console and generated receipts.
pause
goto menu
CMD

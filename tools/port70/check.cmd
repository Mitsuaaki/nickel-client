@echo off
rem Syntax check of the overlay sources (no object files, no link): tools\port70\check.cmd <output file>
rem Regenerates the 1.26.70 tables first (layout + map fragments). Errors are in the output file; exit code 0 = clean.
cd /d %~dp0..\..
if "%~1"=="" (echo usage: check.cmd ^<output file^> & exit /b 9)
rem PY = a Python with capstone and numpy (set it before calling when "python" is not that one)
if not defined PY set PY=python
%PY% tools\port70\layout.py > "%~1" 2>&1 || exit /b 3
%PY% tools\port_map.py sources\minecraft\Minecraft.Windows.exe.ANALYSIS_ONLY build\ingame\mc-1.26.70\Minecraft.Windows.exe 1.26.70.3 tools\port70\map.json >> "%~1" 2>&1 || exit /b 4
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set INC=-Ivendor\imgui -Inative -Ivendor\minhook\include -Ithird_party\luau\VM\include -Ithird_party\luau\Common\include -Ithird_party\luau\Compiler\include -Ithird_party\luau\Ast\include -Ithird_party\luau\Bytecode\include
cl /nologo /Zs /TP -DNOMINMAX -DUNICODE -DWIN32_LEAN_AND_MEAN -D_UNICODE -Dnickel_overlay_EXPORTS %INC% /DWIN32 /D_WINDOWS /EHsc /DNDEBUG -std:c++17 /bigobj /EHa native\menu.cpp native\overlay.cpp >> "%~1" 2>&1
exit /b %errorlevel%

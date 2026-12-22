@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
if not exist tests\host-build mkdir tests\host-build
cl /nologo /std:c++17 /EHsc /W4 /I main\boards\puppy /Fotests\host-build\ /Fetests\host-build\groki_wake_test.exe tests\groki_wake_test.cc main\boards\puppy\groki_wake.cc
if errorlevel 1 exit /b 1
tests\host-build\groki_wake_test.exe
exit /b %ERRORLEVEL%

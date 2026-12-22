@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
if not exist tests\host-build mkdir tests\host-build
cl /nologo /std:c++17 /EHsc /I main\boards\puppy /Fotests\host-build\ /Fetests\host-build\laser_safe_test_run.exe tests\laser_safe_test.cc main\boards\puppy\laser_safe.cc
if errorlevel 1 exit /b 1
tests\host-build\laser_safe_test_run.exe
exit /b %ERRORLEVEL%

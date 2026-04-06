@echo off
IF NOT EXIST build mkdir build
pushd build
cl -FC -Zi ..\code\win32_sound.cpp user32.lib gdi32.lib winmm.lib
popd

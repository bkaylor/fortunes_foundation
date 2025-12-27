@echo off
set Libraries=raylib.lib user32.lib gdi32.lib shell32.lib winmm.lib
set CompilerFlags= /W4 /WX /MD /Zi /FC /nologo 
set LinkerFlags=-subsystem:Console
set LibraryLocation=lib\

cl %CompilerFlags% main.c /I\include /fsanitize=address /link /LIBPATH:%LibraryLocation% %Libraries% %LinkerFlags% -out:main.exe
set LastError=%ERRORLEVEL%

@echo off
gcc main.c .\glad\src\glad.c ^
 -I .\glad\include -I C:\Users\henry\dev\libs\glfw-3.4\include ^
 -L C:\Users\henry\dev\libs\glfw-3.4\lib-mingw-w64 -lglfw3 -lopengl32 -lgdi32 ^
 -o app.exe
.\app.exe
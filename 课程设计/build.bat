@echo off
rem 五子棋课程设计 一键构建 (MinGW g++ / Dev-C++ 自带)
rem 源码编码 GBK, 必须带 -finput-charset=GBK -fexec-charset=GBK
setlocal
cd /d "%~dp0"
set "GPP=g++"
if exist "D:/c++/Dev-Cpp/MinGW64/bin/g++.exe" set "GPP=D:/c++/Dev-Cpp/MinGW64/bin/g++.exe"
if not exist bin mkdir bin
set "CORE=src\board.cpp src\threat.cpp src\vcf.cpp src\vct.cpp src\eval.cpp src\search.cpp src\tt.cpp src\opening.cpp src\wbook.cpp src\nnue.cpp src\rawpolicy.cpp"
echo [1/4] gomoku_gui.exe ...
%GPP% -O3 -std=c++11 -finput-charset=GBK -fexec-charset=GBK -Isrc -Itools -mwindows src\main_gui.cpp %CORE% -o bin\gomoku_gui.exe -lgdi32 || exit /b 1
echo [2/4] gomoku_engine.exe ...
%GPP% -O3 -std=c++11 -finput-charset=GBK -fexec-charset=GBK -Isrc -Itools src\engine.cpp %CORE% -o bin\gomoku_engine.exe || exit /b 1
echo [3/4] gomoku_botzone.exe ...
%GPP% -O3 -std=c++11 -finput-charset=GBK -fexec-charset=GBK -Isrc -Itools src\main_botzone.cpp %CORE% -o bin\gomoku_botzone.exe || exit /b 1
echo [4/4] engine_robust_test.exe ...
%GPP% -O2 -std=c++11 -finput-charset=GBK -fexec-charset=GBK -Isrc -Itools tools\engine_robust_test.cpp -o bin\engine_robust_test.exe || exit /b 1
echo.
echo 构建完成, 可执行文件在 bin\ 下.
echo 运行 GUI: bin\gomoku_gui.exe   (需在含 models\ 的目录下启动以启用 NNUE)
endlocal

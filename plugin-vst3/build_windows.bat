@echo off
setlocal
REM Compilation Windows locale optionnelle (si Visual Studio Build Tools + CMake sont installes)
set "HERE=%~dp0"
set "PLUGIN_NAME=Alien Finisher"
set "BUILD_DIR=%HERE%build-win"

if not "%~1"=="" set "PLUGIN_NAME=%~1"

set "ORT_ARG="
if defined ONNXRUNTIME_ROOT (
  set "ORT_ARG=-DONNXRUNTIME_ROOT=%ONNXRUNTIME_ROOT%"
  echo [Alien Finisher] ONNX Runtime detecte : %ONNXRUNTIME_ROOT%
) else (
  echo [Alien Finisher] ONNXRUNTIME_ROOT non defini : compilation en mode DSP autonome.
)

cmake -S "%HERE%." -B "%BUILD_DIR%" -A x64 -DOSF_PRODUCT_NAME="%PLUGIN_NAME%" -DOSF_COPY_PLUGIN_AFTER_BUILD=OFF %ORT_ARG%
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%

cmake --build "%BUILD_DIR%" --config Release --parallel
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%

ctest --test-dir "%BUILD_DIR%" --build-config Release --output-on-failure
if %ERRORLEVEL% NEQ 0 exit /b %ERRORLEVEL%

echo.
echo [OK] Build Windows termine :
echo   - Standalone : %BUILD_DIR%\OneShotForge_artefacts\Release\Standalone\%PLUGIN_NAME%.exe
echo   - VST3       : %BUILD_DIR%\OneShotForge_artefacts\Release\VST3\%PLUGIN_NAME%.vst3
pause

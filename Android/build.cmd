@echo off
setlocal enabledelayedexpansion
pushd "%~dp0"

:: 1. Resolve JAVA_HOME
if not defined JAVA_HOME (
    for /d %%D in ("%~dp0..\.toolchain\jdk\jdk-*") do set "JAVA_HOME=%%~fD"
)
if not exist "%JAVA_HOME%\bin\javac.exe" (
    echo [ERROR] JAVA_HOME not found. Install JDK 17 or run toolchain setup.
    exit /b 1
)

:: 2. Resolve ANDROID_SDK_ROOT
if not defined ANDROID_SDK_ROOT (
    if exist "%~dp0..\.toolchain\sdk\platforms\android-34\android.jar" (
        for %%S in ("%~dp0..\.toolchain\sdk") do set "ANDROID_SDK_ROOT=%%~fS"
    ) else if exist "%LOCALAPPDATA%\Android\Sdk\platforms\android-34\android.jar" (
        set "ANDROID_SDK_ROOT=%LOCALAPPDATA%\Android\Sdk"
    )
)
set "PLATFORM_JAR=%ANDROID_SDK_ROOT%\platforms\android-34\android.jar"
set "BUILD_TOOLS=%ANDROID_SDK_ROOT%\build-tools\34.0.0"
set "NDK_BIN=%ANDROID_SDK_ROOT%\ndk\26.3.11579264\toolchains\llvm\prebuilt\windows-x86_64\bin"

if not exist "%PLATFORM_JAR%" (
    echo [ERROR] Android platform-34 not found under %ANDROID_SDK_ROOT%
    exit /b 1
)
if not exist "%NDK_BIN%\aarch64-linux-android24-clang++.cmd" (
    echo [ERROR] Android NDK r26d clang++ not found under %NDK_BIN%
    exit /b 1
)

set "OUT_DIR=%TEMP%\poying_apk_build"
if exist "%OUT_DIR%" rmdir /s /q "%OUT_DIR%"
mkdir "%OUT_DIR%\res_flat" "%OUT_DIR%\gen" "%OUT_DIR%\classes" "%OUT_DIR%\stage\lib\arm64-v8a" "%OUT_DIR%\stage\lib\armeabi-v7a" "%OUT_DIR%\stage\lib\x86_64"

echo [1/5] Compiling native C++17 shared libraries (arm64-v8a, armeabi-v7a, x86_64)...
call "%NDK_BIN%\aarch64-linux-android24-clang++.cmd" -O2 -std=c++17 -fPIC -shared -static-libstdc++ -Wl,-z,max-page-size=16384 -s ^
    jni\PoyingAndroid.cpp -o "%OUT_DIR%\stage\lib\arm64-v8a\libPoying.so" -lGLESv2 -llog -lm
if errorlevel 1 exit /b 1

call "%NDK_BIN%\armv7a-linux-androideabi24-clang++.cmd" -O2 -std=c++17 -fPIC -shared -static-libstdc++ -s ^
    jni\PoyingAndroid.cpp -o "%OUT_DIR%\stage\lib\armeabi-v7a\libPoying.so" -lGLESv2 -llog -lm
if errorlevel 1 exit /b 1

call "%NDK_BIN%\x86_64-linux-android24-clang++.cmd" -O2 -std=c++17 -fPIC -shared -static-libstdc++ -Wl,-z,max-page-size=16384 -s ^
    jni\PoyingAndroid.cpp -o "%OUT_DIR%\stage\lib\x86_64\libPoying.so" -lGLESv2 -llog -lm
if errorlevel 1 exit /b 1

echo [2/5] Packaging Android resources with aapt2...
"%BUILD_TOOLS%\aapt2.exe" compile --dir res -o "%OUT_DIR%\res_flat\res.zip"
if errorlevel 1 exit /b 1

"%BUILD_TOOLS%\aapt2.exe" link -I "%PLATFORM_JAR%" ^
    --manifest AndroidManifest.xml ^
    --java "%OUT_DIR%\gen" ^
    -o "%OUT_DIR%\base.apk" ^
    "%OUT_DIR%\res_flat\res.zip"
if errorlevel 1 exit /b 1

echo [3/5] Compiling Java sources and converting to DEX...
"%JAVA_HOME%\bin\javac.exe" -encoding UTF-8 --release 11 -cp "%PLATFORM_JAR%" -d "%OUT_DIR%\classes" ^
    "%OUT_DIR%\gen\com\poying\game\R.java" ^
    src\com\poying\game\PoyingBridge.java ^
    src\com\poying\game\TouchOverlayView.java ^
    src\com\poying\game\MainActivity.java
if errorlevel 1 exit /b 1

set "CLASS_FILES="
for /r "%OUT_DIR%\classes" %%C in (*.class) do set "CLASS_FILES=!CLASS_FILES! "%%C""
call "%BUILD_TOOLS%\d8.bat" --min-api 24 --lib "%PLATFORM_JAR%" --output "%OUT_DIR%\stage" !CLASS_FILES!
if errorlevel 1 exit /b 1

echo [4/5] Assembling and aligning APK...
copy /y "%OUT_DIR%\base.apk" "%OUT_DIR%\unaligned.apk" >nul
pushd "%OUT_DIR%\stage"
"%JAVA_HOME%\bin\jar.exe" -uf "%OUT_DIR%\unaligned.apk" classes.dex lib
if errorlevel 1 ( popd & exit /b 1 )
popd

"%BUILD_TOOLS%\zipalign.exe" -p -f 4 "%OUT_DIR%\unaligned.apk" "%OUT_DIR%\aligned.apk"
if errorlevel 1 exit /b 1

echo [5/5] Signing and verifying Poying.apk...
set "KEYSTORE=%~dp0poying-release.keystore"
if not exist "%KEYSTORE%" (
    "%JAVA_HOME%\bin\keytool.exe" -genkeypair -v -keystore "%KEYSTORE%" -storepass poying123 -keypass poying123 ^
        -alias poying -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Poying, OU=Game, O=Poying, L=CN, S=CN, C=CN" >nul 2>&1
)

set "FINAL_APK=%~dp0..\Poying.apk"
call "%BUILD_TOOLS%\apksigner.bat" sign --ks "%KEYSTORE%" --ks-key-alias poying --ks-pass pass:poying123 --key-pass pass:poying123 ^
    --v1-signing-enabled true --v2-signing-enabled true --v3-signing-enabled true ^
    --out "%FINAL_APK%" "%OUT_DIR%\aligned.apk"
if errorlevel 1 exit /b 1

call "%BUILD_TOOLS%\apksigner.bat" verify --verbose "%FINAL_APK%" >nul
if errorlevel 1 exit /b 1

rmdir /s /q "%OUT_DIR%"
echo [SUCCESS] Built and verified: %FINAL_APK%
popd
exit /b 0

@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "rc=1"
set "log=%TEMP%\Kunzite-%RANDOM%-%RANDOM%.tmp"
set "checkonly="
if /i "%~1"=="-Check" set "checkonly=1"
if /i "%~1"=="--check" set "checkonly=1"
if not "%~1"=="" if not defined checkonly (popd&exit /b 2)
call :main
set "rc=%errorlevel%"
if exist "%log%" del /q "%log%"
popd
if not "%rc%"=="0" echo RAM boot stopped. Check the message above.
if "%~1"=="" pause
exit /b %rc%

:main
certutil -hashfile "kunzite-gic-access.img" SHA256 | findstr /i /x "fea9e9b9858d4092fe02e502f727281ea45e34cb6392b60b768e85b1e46c4f97" >nul || (echo SHA256 failed for kunzite-gic-access.img&exit /b 1)
certutil -hashfile "mu.efi" SHA256 | findstr /i /x "f93245a0ff033b6d78379d4411066c5af8a8b1f45084b08c3b47c30a0f0c6acb" >nul || (echo SHA256 failed for mu.efi&exit /b 1)
echo Images verified.
if defined checkonly exit /b 0
set "fb=fastboot.exe"
if exist "platform-tools\fastboot.exe" set "fb=platform-tools\fastboot.exe"
set "trace=%~dp0boot.log"
>"%trace%" echo Silicium RAM boot v2
echo [1/4] Checking USB device...
call :device || exit /b 1
if defined receiver goto ready
if defined pending goto waitusb
if not defined id (echo Connect one phone in bootloader fastboot.&exit /b 1)
"%fb%" -s "%id%" getvar product >"%log%" 2>&1 || goto failed
type "%log%" >>"%trace%"
findstr /r /x /c:"product: *kunzite *" /c:"(bootloader) *product: *kunzite *" "%log%" >nul || goto failed
"%fb%" -s "%id%" getvar is-userspace >"%log%" 2>&1 || goto failed
findstr /r /x /c:"is-userspace: *no *" /c:"(bootloader) *is-userspace: *no *" "%log%" >nul || goto failed
"%fb%" -s "%id%" boot kunzite-gic-access.img || exit /b 1
:waitusb
echo [2/4] Waiting for KZEFIRAM01. Question marks during USB reconnect are normal.
echo If stuck for 10 seconds, reconnect the USB cable once. Do not reboot yet.
for /l %%i in (1,1,60) do (
 call :device || exit /b 1
 if defined receiver goto ready
 ping -n 2 127.0.0.1 >nul
)
echo RAM receiver timeout. Check boot.log and restart from stock FASTBOOT.
exit /b 1
:ready
echo [3/4] KZEFIRAM01 detected. Checking receiver...
"%fb%" -s KZEFIRAM01 getvar product >"%log%" 2>&1 || goto failed
type "%log%" >>"%trace%"
findstr /r /x /c:"product: *kunzite-efi-ram *" /c:"(bootloader) *product: *kunzite-efi-ram *" "%log%" >nul || goto failed
"%fb%" -s KZEFIRAM01 oem reserve-framebuffer || exit /b 1
"%fb%" -s KZEFIRAM01 getvar fb-start-memory >"%log%" 2>&1 || goto failed
type "%log%" >>"%trace%"
findstr /r /c:"\<type=00\>" "%log%" >nul || goto failed
echo [4/4] Sending WinPE to RAM...
>>"%trace%" echo stage mu.efi
"%fb%" -s KZEFIRAM01 stage mu.efi || exit /b 1
"%fb%" -s KZEFIRAM01 oem run || exit /b 1
>>"%trace%" echo oem run OK
echo RAM launch accepted. Wait for CMD on the phone.
exit /b 0
:device
set "id="
set "receiver="
set "pending="
"%fb%" devices >"%log%" || exit /b 1
>>"%trace%" echo USB %time%
type "%log%" >>"%trace%"
for %%a in ("%log%") do if %%~za==0 exit /b 0
findstr /r /v /x /c:"[a-zA-Z0-9._?-][a-zA-Z0-9._?-]*[ 	][ 	]*fastboot[ 	]*" "%log%" >nul
if not errorlevel 1 goto failed
for /f "usebackq tokens=1" %%s in ("%log%") do (
 if defined id (echo Connect only one phone.&exit /b 1)
 set "id=%%s"
)
if not defined id exit /b 0
if not "%id:?=%"=="%id%" (
 set "pending=1"
 set "id="
 exit /b 0
)
if "%id%"=="KZEFIRAM01" set "receiver=1"
exit /b 0
:failed
type "%log%" >>"%trace%"
echo Unexpected fastboot response:
type "%log%"
exit /b 1

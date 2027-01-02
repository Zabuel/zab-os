@echo off
rem Compile Zab-OS Coffre avec le compilateur C# livre avec Windows (.NET Framework 4.8) : rien a installer
setlocal
set NET=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319
"%NET%\csc.exe" /nologo /target:winexe /utf8output /codepage:65001 /out:"%~dp0ZabOSCoffre.exe" ^
  /win32icon:"%~dp0coffre.ico" /resource:"%~dp0coffre.ico",coffre.ico ^
  /resource:"%~dp0Window.xaml",Window.xaml ^
  /lib:"%NET%\WPF" /r:PresentationFramework.dll /r:PresentationCore.dll /r:WindowsBase.dll /r:System.Xaml.dll ^
  /r:System.Web.Extensions.dll /r:System.Management.dll "%~dp0ZabOSCoffre.cs"

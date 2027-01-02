// Quelles applications entrent dans le firmware. Sans selection.h (ecrit par tools/zab_builder.py),
// toutes : une compilation ordinaire ne change pas. Une appli a 0 n'est plus citee par le menu, et
// l'editeur de liens retire alors son code
#pragma once
#if __has_include("selection.h")
#include "selection.h"
#endif

// ONLY(Dice, runDice) : la fonction si l'appli est retenue, nullptr sinon
#define ONLY(app, ...) ZAB_PICK(HAS_##app, __VA_ARGS__)
#define ZAB_PICK(flag, ...) ZAB_PICK_(flag, __VA_ARGS__)
#define ZAB_PICK_(flag, ...) ZAB_PICK_##flag(__VA_ARGS__)
#define ZAB_PICK_1(...) __VA_ARGS__
#define ZAB_PICK_0(...) nullptr

#ifndef HAS_WebRadio
#define HAS_WebRadio 1
#endif
#ifndef HAS_WorldClock
#define HAS_WorldClock 1
#endif
#ifndef HAS_Transfer
#define HAS_Transfer 1
#endif
#ifndef HAS_Weather
#define HAS_Weather 1
#endif
#ifndef HAS_MusicPlayer
#define HAS_MusicPlayer 1
#endif
#ifndef HAS_VoiceMemo
#define HAS_VoiceMemo 1
#endif
#ifndef HAS_SoundMeter
#define HAS_SoundMeter 1
#endif
#ifndef HAS_Vault
#define HAS_Vault 1
#endif
#ifndef HAS_TaskList
#define HAS_TaskList 1
#endif
#ifndef HAS_Torch
#define HAS_Torch 1
#endif
#ifndef HAS_Morse
#define HAS_Morse 1
#endif
#ifndef HAS_SoundBox
#define HAS_SoundBox 1
#endif
#ifndef HAS_MooBox
#define HAS_MooBox 1
#endif
#ifndef HAS_Tuner
#define HAS_Tuner 1
#endif
#ifndef HAS_Metronome
#define HAS_Metronome 1
#endif
#ifndef HAS_Relax
#define HAS_Relax 1
#endif
#ifndef HAS_CarTravel
#define HAS_CarTravel 1
#endif
#ifndef HAS_Fireworks
#define HAS_Fireworks 1
#endif
#ifndef HAS_Keyboard
#define HAS_Keyboard 1
#endif
#ifndef HAS_AirMouse
#define HAS_AirMouse 1
#endif
#ifndef HAS_ShortCut
#define HAS_ShortCut 1
#endif
#ifndef HAS_Gamepad
#define HAS_Gamepad 1
#endif
#ifndef HAS_SpiritLevel
#define HAS_SpiritLevel 1
#endif
#ifndef HAS_Remote
#define HAS_Remote 1
#endif
#ifndef HAS_QrCode
#define HAS_QrCode 1
#endif
#ifndef HAS_Notepad
#define HAS_Notepad 1
#endif
#ifndef HAS_Calculator
#define HAS_Calculator 1
#endif
#ifndef HAS_Converter
#define HAS_Converter 1
#endif
#ifndef HAS_Dice
#define HAS_Dice 1
#endif
#ifndef HAS_PassBomb
#define HAS_PassBomb 1
#endif
#ifndef HAS_MarbleMaze
#define HAS_MarbleMaze 1
#endif
#ifndef HAS_Tightrope
#define HAS_Tightrope 1
#endif
#ifndef HAS_Bricks
#define HAS_Bricks 1
#endif
#ifndef HAS_Echo
#define HAS_Echo 1
#endif
#ifndef HAS_Vocalize
#define HAS_Vocalize 1
#endif
#ifndef HAS_ReflexDuel
#define HAS_ReflexDuel 1
#endif
#ifndef HAS_WordRain
#define HAS_WordRain 1
#endif
#ifndef HAS_Minesweeper
#define HAS_Minesweeper 1
#endif
#ifndef HAS_Hangman
#define HAS_Hangman 1
#endif
#ifndef HAS_MysteryWord
#define HAS_MysteryWord 1
#endif
#ifndef HAS_NumbersLetters
#define HAS_NumbersLetters 1
#endif
#ifndef HAS_Alarm
#define HAS_Alarm 1
#endif
#ifndef HAS_Countdown
#define HAS_Countdown 1
#endif
#ifndef HAS_Stopwatch
#define HAS_Stopwatch 1
#endif
#ifndef HAS_Pomodoro
#define HAS_Pomodoro 1
#endif
#ifndef HAS_DaysLeft
#define HAS_DaysLeft 1
#endif
#ifndef HAS_Calendar
#define HAS_Calendar 1
#endif
#ifndef HAS_UsbDrive
#define HAS_UsbDrive 1
#endif
#ifndef HAS_Charge
#define HAS_Charge 1
#endif
#ifndef HAS_News
#define HAS_News 1
#endif
#ifndef HAS_Gps
#define HAS_Gps 1
#endif
#ifndef HAS_Speedometer
#define HAS_Speedometer 1
#endif
#ifndef HAS_GpsTrack
#define HAS_GpsTrack 1
#endif
#ifndef HAS_FindBack
#define HAS_FindBack 1
#endif
#ifndef HAS_Geocaching
#define HAS_Geocaching 1
#endif
#ifndef HAS_ZoneAlert
#define HAS_ZoneAlert 1
#endif
#ifndef HAS_SunClock
#define HAS_SunClock 1
#endif
#ifndef HAS_RadioAnalyzer
#define HAS_RadioAnalyzer 1
#endif
#ifndef HAS_BleScan
#define HAS_BleScan 1
#endif
#ifndef HAS_BleRadar
#define HAS_BleRadar 1
#endif
#ifndef HAS_MeshChat
#define HAS_MeshChat 1
#endif
#ifndef HAS_Wallpaper
#define HAS_Wallpaper 1
#endif
#ifndef HAS_Assistant
#define HAS_Assistant 1
#endif

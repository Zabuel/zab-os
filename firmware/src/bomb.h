// La bombe de PassBomb en pixel art 16x16, partagee par le jeu et son icone.
// o : contour, b : corps, h : reflet, c : bouchon, f : meche, . : vide
#pragma once

constexpr int BOMB_SIZE = 16;
constexpr int BOMB_SPARK_X = 12, BOMB_SPARK_Y = 4;  // bout de la meche
const char* const BOMB_ART[BOMB_SIZE] = {
    "................",
    "........ff......",
    ".......f..f.....",
    "......cc...f....",
    ".....cccc.......",
    ".....cccc.......",
    "....oooooo......",
    "..oobbbbbboo....",
    "..obhhbbbbbo....",
    ".obhhbbbbbbbo...",
    ".obhbbbbbbbbo...",
    ".obbbbbbbbbbo...",
    ".obbbbbbbbbbo...",
    "..obbbbbbbbo....",
    "..oobbbbbboo....",
    "....oooooo......",
};

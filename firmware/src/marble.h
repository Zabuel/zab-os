// Pixel art de Marble Maze, en deux couleurs ('#' : couleur de zab-os), partage par le jeu et son icone.
#pragma once

const char* const MARBLE_ART[] = {".##.", "#.##", "####", ".##."};
const char* const HOLE_ART[] = {".##.", "#..#", "#..#", ".##."};
const char* const FLAG_ART[] = {"##.#.", "#.#.#", "##.#.", "#....", "#...."};

constexpr int MAZE_ICON_SIZE = 16;
const char* const MAZE_ICON[MAZE_ICON_SIZE] = {
    "################",
    "#.......#......#",
    "#..##...#..##..#",
    "#.#.##..#.#..#.#",
    "#.####..#.#..#.#",
    "#..##...#..##..#",
    "#.......#......#",
    "#####...#......#",
    "#..............#",
    "#.......########",
    "#...#...#.##.#.#",
    "#...#...#.#.#.##",
    "#...#.....##.#.#",
    "#...#.....#....#",
    "#...#.....#....#",
    "################",
};

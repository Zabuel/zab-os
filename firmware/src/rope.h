// Pixel art de Tightrope. Le funambule : la moitie gauche, la droite est son reflet.
// t chapeau, r rouge, w blanc, s S peau, k yeux, y poids, o balancier, p pantalon, b chaussures
#pragma once

constexpr int ROPE_HALF = 16, ROPE_WIDTH = 2 * ROPE_HALF, ROPE_HEIGHT = 24;
const char* const ROPE_MAN[ROPE_HEIGHT] = {
    "............tttt",
    "............tttt",
    "............rrrr",
    "..........tttttt",
    "...........sssss",
    "...........skkss",
    "...........skkss",
    "...........sssss",
    "...........ssrrr",
    "............ssss",
    "..........wwwwww",
    ".........rrrrrrr",
    "........ssr.wwww",
    "yy.....ss...rrrr",
    "yyoooooSSoooowww",
    "yy......S...rrrr",
    "............pppp",
    "...........ppppp",
    "...........ppp..",
    "...........pp...",
    "...........pp...",
    "...........pp...",
    "..........bbb...",
    "..........bbb...",
};

constexpr int ROPE_ICON_SIZE = 16;
const char* const ROPE_ICON[ROPE_ICON_SIZE] = {
    "......tttt......",
    "....tttttttt....",
    ".....ssssss.....",
    ".....sksSks.....",
    ".....ssssss.....",
    "......wwww......",
    "....s.rrrr.s....",
    "yy..sswwwwss..yy",
    "yyooSorrrroSooyy",
    "yy....pppp....yy",
    "......p..p......",
    "......p..p......",
    ".....bb..bb.....",
    "tttttttttttttttt",
    ".t............t.",
    ".t............t.",
};

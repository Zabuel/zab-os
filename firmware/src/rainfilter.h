// Pluie dans la voiture : timbre tire d'un extrait ecoute (filtre a 10 coefficients) et deux
// couches de gouttes, la lointaine plus faible et plus sourde. Genere par calcul.
#pragma once

constexpr int RAIN_ORDER = 10;
const float RAIN_FILTER[RAIN_ORDER] = {1.7615093f, -1.2376317f, 0.5224178f, -0.2378124f, 0.1820902f, -0.1791861f, 0.2031423f, -0.1737168f, 0.0965720f, -0.0351684f};
constexpr float RAIN_NEAR_GRAIN = 2.218769f;
constexpr float RAIN_FAR_GRAIN = 1.052466f;
constexpr float RAIN_FAR_CUT = 0.347815f;

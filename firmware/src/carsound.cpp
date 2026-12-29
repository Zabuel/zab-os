// Porte de la maquette ecoutee et validee sur le PC.
#include "carsound.h"

#include <math.h>

#include "rainfilter.h"
#include "wiperknock.h"

namespace car {

constexpr float HEAT_GAIN = 0.396f;  // chauffage au volume 10
namespace {

constexpr float DT = 1.0f / RATE;
constexpr float GEARS[] = {120, 68, 46, 34, 27, 22};  // tours/min par km/h
constexpr float ACCEL = 3.6f, BRAKE = 5.5f;           // km/h par seconde
constexpr float WHINE[5] = {409, 635, 1004, 1079, 1273};
constexpr float WHINE_AMP[5] = {0.5f, 0.6f, 1.0f, 0.9f, 0.75f};

float table[513];

// "turns" : phase en tours, positive
inline float wave(float turns) {
    const float x = (turns - int(turns)) * 512.0f;
    const int i = int(x);
    return table[i] + (table[i + 1] - table[i]) * (x - i);
}

inline void step(float& phase, float hz, float wrap = 1.0f) {
    phase += hz * DT;
    if (phase >= wrap) phase -= wrap;
}

bool stops(int event) { return event == STOP || event == LIGHT || event == TOLL || event == ARRIVAL; }

}  // namespace

float Drive::unit() {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (seed >> 8) * (1.0f / 16777216.0f);
}

void Drive::Biquad::set(float hz, bool high) {
    const float w = 6.2831853f * hz / RATE, c = cosf(w), alpha = sinf(w) * 0.7071f, a0 = 1 + alpha;
    b0 = (high ? 1 + c : 1 - c) / 2 / a0;
    b1 = (high ? -(1 + c) : 1 - c) / a0;
    b2 = b0;
    a1 = -2 * c / a0;
    a2 = (1 - alpha) / a0;
}

void Drive::begin(uint32_t from) {
    for (int i = 0; i <= 512; i++) table[i] = sinf(i * 6.2831853f / 512);
    seed = from | 1;
    voice.begin(RATE, table);
    fanHigh.set(70, true);
    fanLow.set(280, false);
    for (int i = 0; i < MIX_COUNT; i++) level[i] = options.volume[i] / 10.0f;
    if (!options.heating) level[MIX_HEAT] = 0;
    newTrip();
}

// Troncon fixe (route a 80 sous la pluie), pour comparer avec les extraits
void Drive::demo(int context, int kmh, int weather) {
    count = index = 0;
    add(context, kmh, NONE, 2000, 0, weather);
    total = left = 2000;
    pending = -1;
    phase = DRIVING;
    speed = kmh;
    gear = kmh > 100 ? 6 : 5;
    rpm = rpmTarget = speed * GEARS[gear - 1];
    mixRain = weather == DRIZZLE;
    mixStorm = weather == STORM;
    mixWind = weather == WIND;
    options.traffic = 0;  // seules les voitures demandees par meet()
    ambience = false;
    nextKm = 0;
    markCount = markAt = 0;
    publish();
}

void Drive::add(int context, int limit, int event, float length, int value, int weather, bool tunnel) {
    if (count >= MAX_SEGMENTS) return;
    trip[count++] = {uint8_t(context), uint8_t(limit),  uint8_t(event), uint8_t(weather),
                     tunnel,           unit() < 0.5f,   uint8_t(value), length};
}

// Ville, campagne, route, autoroute puis retour en ville, tire au hasard
void Drive::newTrip() {
    auto weather = [&]() {
        if (options.sky == SUNNY) return int(CALM);
        if (options.sky == RAINY) return int(DRIZZLE);
        if (options.sky == THUNDER) return int(STORM);
        const float r = unit();
        return int(r < 0.4f ? CALM : r < 0.7f ? DRIZZLE : r < 0.85f ? WIND : STORM);
    };
    auto town = [&](int parts, int sky) {
        for (int i = 0; i < parts; i++) {
            const float r = unit();
            const int limit = unit() < 0.2f ? 30 : 50;
            const float length = between(100, 500);
            if (r < 0.35f) add(CITY, limit, STOP, length, int(between(3, 8)), sky);
            else if (r < 0.6f) add(CITY, limit, LIGHT, length, int(between(8, 20)), sky);
            else add(CITY, limit, TURN, length, int(between(30, 90)), sky);
        }
    };
    // au moins un environnement : la ville si tout a ete retire
    const bool city = options.city || !(options.highway || options.road || options.country);
    count = index = 0;
    pending = -1;
    if (city) town(3 + int(unit() * 3), weather());

    int sky = weather();
    if (options.country) {
        for (int i = 0, parts = 2 + int(unit() * 2); i < parts; i++) {
            const bool bend = unit() < 0.3f;
            // au rond-point, "value" est le numero de la sortie
            add(COUNTRY, 80, bend ? TURN : ROUNDABOUT, between(1500, 5000), bend ? int(between(30, 70)) : 1 + int(unit() * 3), sky);
        }
    }
    sky = weather();
    if (options.road) {
        for (int i = 0, parts = 2 + int(unit() * 2); i < parts; i++) {
            const bool slow = unit() < 0.3f;
            add(ROAD, unit() < 0.5f ? 90 : 110, slow ? SLOW : NONE, between(3000, 8000), slow ? 45 : 0, sky);
        }
    }
    sky = weather();
    if (options.highway) {
        for (int i = 0, parts = 3 + int(unit() * 3); i < parts; i++) {
            const int limit = unit() < 0.5f ? 110 : 130;
            const bool last = i == parts - 1;
            add(HIGHWAY, limit, last ? TOLL : NONE, between(5000, 15000), last ? 7 : 0, sky);
            if (!last && unit() < 0.5f) add(HIGHWAY, limit, NONE, between(300, 1200), 0, sky, true);
            if (unit() < 0.25f) sky = weather();
        }
    }
    sky = weather();
    if (city) {
        town(1 + int(unit() * 2), sky);
        add(CITY, 30, ARRIVAL, between(100, 300), 8, sky);
    } else {  // sans ville, on arrive sur le dernier type de route
        const int context = trip[count - 1].context;
        add(context, context == COUNTRY ? 80 : context == ROAD ? 90 : 110, ARRIVAL, between(400, 900), 8, sky);
    }

    total = 0;
    for (int i = 0; i < count; i++) total += trip[i].length;
    left = trip[0].length;
    odometer = 0;
    nextKm = 0;
    markCount = markAt = 0;
    phase = DRIVING;
    blink = false;
    publish();
}

// A chaque kilometre, entre 0 et "traffic" voitures, placees au hasard
void Drive::traffic(bool tunnel) {
    if (odometer >= nextKm) {
        const int most = options.traffic < 16 ? options.traffic : 16;
        markCount = most > 0 ? int(unit() * (most + 1)) : 0;
        if (markCount > most) markCount = most;
        for (int i = 0; i < markCount; i++) {  // ranges au fur et a mesure
            const float at = nextKm + between(0, 1000);
            int j = i;
            for (; j > 0 && marks[j - 1] > at; j--) marks[j] = marks[j - 1];
            marks[j] = at;
        }
        markAt = 0;
        nextKm += 1000;
    }
    if (markAt < markCount && odometer >= marks[markAt]) {
        markAt++;
        if (speed >= 15 && !tunnel) meet();
    }
}

void Drive::meet() {
    for (Other& other : others) {
        if (other.on) continue;
        other = Other();
        other.on = true;
        other.overtake = trip[index].context == HIGHWAY;
        other.truck = !other.overtake && unit() < 0.2f;
        other.power = between(0.8f, 1.0f);
        break;
    }
}

float Drive::endSpeed() const {
    const Segment& s = trip[index];
    if (stops(s.event)) return 0;
    if (s.event == TURN) return fmaxf(14, 48 - s.value * 0.35f);
    if (s.event == ROUNDABOUT) return 24;
    if (s.event == SLOW) return s.value;
    return index + 1 < count ? fminf(s.limit, trip[index + 1].limit) : 0;
}

void Drive::advance() {
    if (++index >= count) {
        const int asked = pending;  // newTrip() l'efface
        newTrip();
        if (asked >= 0) {
            trip[0].weather = asked;
            publish();
        }
        return;
    }
    left = trip[index].length;
    phase = DRIVING;
}

void Drive::skip() {
    if (phase == WAITING || phase == HOLDING) {
        // au feu, on laisse le temps de le voir passer au vert
        timer = phase == WAITING && trip[index].event == LIGHT && timer > RATE ? RATE : 0;
        return;
    }
    const float v = speed / 3.6f, vf = endSpeed() / 3.6f;
    left = fminf(left, fmaxf(0.0f, (v * v - vf * vf) / (2 * BRAKE / 3.6f)) + 150);
}

// Dans un tunnel on n'entend pas le temps : il vaut aussi pour l'etape a la sortie
void Drive::nextWeather(int weather) {
    if (index + 1 >= count) {
        pending = weather;
        return;
    }
    for (int i = index + 1; i < count; i++) {
        trip[i].weather = weather;
        if (!trip[i].tunnel) break;
    }
}

void Drive::publish() {
    const Segment& s = trip[index];
    status.context = s.context;
    status.limit = s.limit;
    status.weather = s.weather;
    status.tunnel = s.tunnel;
    int ahead = s.event, value = s.value;
    if (ahead == NONE && index + 1 < count) {
        if (trip[index + 1].tunnel) {
            ahead = TUNNEL;
        } else if (trip[index + 1].limit != s.limit) {
            ahead = LIMIT;
            value = trip[index + 1].limit;
        }
    }
    status.ahead = ahead;
    status.aheadValue = value;
    status.aheadLeft = s.left;
    status.metres = int(fmaxf(0.0f, left));
    status.speed = int(speed + 0.5f);
    status.gear = gear;
    status.waiting = phase == WAITING;
    status.day = options.sky == SUNNY;
    for (int i = 0; i < CARS; i++) {
        const Other& other = others[i];
        status.car[i] = !other.on ? NO_CAR : (other.overtake ? OVERTAKING : ONCOMING) + (other.truck ? TRUCK : 0);
        status.carAt[i] = int(other.at * 10);
    }
    status.green = phase == WAITING && s.event == LIGHT && timer <= RATE;  // la derniere seconde
    status.hold = phase == HOLDING ? 1000 - int(1000.0f * (timer > 0 ? timer : 0) / holdTime) : -1;
    status.next = index + 1 < count ? trip[index + 1].context : CITY;
    status.odometer = int(odometer * 10);
    float rest = fmaxf(0.0f, left);
    for (int i = index + 1; i < count; i++) rest += trip[i].length;
    status.remaining = int(rest);
    // Duree restante : chaque troncon a sa vitesse, plus les arrets
    float seconds = fmaxf(0.0f, left) / (s.limit / 3.6f);
    for (int i = index; i < count; i++) {
        if (i > index) seconds += trip[i].length / (trip[i].limit / 3.6f);
        if (stops(trip[i].event)) seconds += trip[i].value + 8;
    }
    status.eta = int(seconds);
    status.progress = total > 0 ? int((total - rest) * 1000 / total) : 0;
}

void Drive::control() {
    const float span = BLOCK * DT;
    const Segment& s = trip[index];

    // Conduite : la vitesse visee selon la phase
    float goal = 0;
    const float final = endSpeed();
    blink = false;
    if (phase == DRIVING) {
        const float v = speed / 3.6f, vf = final / 3.6f;
        const float braking = fmaxf(0.0f, (v * v - vf * vf) / (2 * BRAKE / 3.6f));
        goal = left <= braking + 2 ? fmaxf(final, 6) : s.limit;
        blink = (s.event == TURN || s.event == ROUNDABOUT) && left < braking + 45;
        left -= speed / 3.6f * span;
        odometer += speed / 3.6f * span;
        if (left <= 0) {
            left = 0;
            if (stops(s.event)) {
                phase = STOPPING;
            } else if (s.event == TURN) {
                phase = HOLDING;
                timer = holdTime = int(RATE * (1 + s.value / 45.0f));
            } else if (s.event == ROUNDABOUT || s.event == SLOW) {
                phase = HOLDING;
                // au rond-point, plus la sortie est loin, plus on tourne longtemps
                timer = holdTime = s.event == SLOW ? RATE * 9 : int(RATE * (3.5f + 1.5f * s.value));
            } else {
                advance();
            }
        }
    } else if (phase == STOPPING) {
        odometer += speed / 3.6f * span;  // les derniers metres, jusqu'a l'arret complet
        if (speed < 0.05f) {
            speed = 0;
            phase = WAITING;
            voice.brake();  // entendu sur le camion seulement
            timer = s.value * RATE;
        }
    } else if (phase == WAITING) {
        if ((timer -= BLOCK) <= 0) advance();
    } else {
        goal = final;
        odometer += speed / 3.6f * span;
        blink = s.event == TURN;
        if ((timer -= BLOCK) <= 0) advance();
    }
    const Segment& now = trip[index];
    const int move = goal > speed + 1 ? 1 : goal < speed - 1 ? -1 : 0;
    speed += fmaxf(-BRAKE * span, fminf(ACCEL * span, goal - speed));

    // Boite automatique, avec le temps d'un debrayage
    if (shift > 0) {
        shift -= BLOCK;
    } else if (move > 0 && gear < 6 && speed * GEARS[gear - 1] > 2800) {
        gear++;
        shift = int(RATE * 0.9f);
    } else if (gear > 1 && speed * GEARS[gear - 1] < (move < 0 ? 2000 : 1350)) {
        gear--;
        shift = int(RATE * (move < 0 ? 0.55f : 0.9f));
    }
    rpmTarget = fmaxf(850.0f, speed * GEARS[gear - 1]);
    loadTarget = shift > RATE * 0.45f ? 0.0f : move > 0 ? 1.0f : move < 0 ? 0.25f : 0.5f;

    // Meteo : elle change en quelques secondes, le tunnel presque aussitot
    const float slow = span / 4, quick = span / 0.8f;
    mixRain += ((now.weather == DRIZZLE) - mixRain) * slow;
    mixWind += ((now.weather == WIND) - mixWind) * slow;
    mixStorm += ((now.weather == STORM) - mixStorm) * slow;
    mixTunnel += (float(now.tunnel) - mixTunnel) * quick;

    if ((toneWait -= BLOCK) <= 0) {
        toneWait = RATE * 3;
        toneTarget = between(0.9f, 1.1f);
    }
    if ((gust -= BLOCK) <= 0) {
        gust = RATE * 2;
        windTarget = between(0.04f, 0.2f);
    }
    if (mixStorm > 0.001f && (nextStrike -= BLOCK) <= 0) {
        nextStrike = int(RATE * between(9, 20));
        strike = between(0.6f, 1.2f);
    }

    // Essuie-glaces
    wiping = now.weather == DRIZZLE || now.weather == STORM;
    if (wiping && (knockWait -= BLOCK) <= 0) {
        knockWait = int(RATE * (now.weather == STORM ? between(0.68f, 0.72f) : between(0.84f, 0.90f)));
        knockPos = 0;
        knockSide = side;
        side ^= 1;
    }
    step(wobblePhase, BLOCK / 1.74f);
    const float wobble = 1 + 0.035f * wave(wobblePhase);
    for (int i = 0; i < 5; i++) whineStep[i] = WHINE[i] * wobble * DT;

    // Paquets d'eau sur le pare-brise
    splashEnv = 0;
    if (splashN < splashLen) {
        const float u = wave(0.5f * splashN / splashLen);
        splashEnv = splashAmp * u * sqrtf(u);
        splashN += BLOCK;
    } else if (wiping && (splashWait -= BLOCK) <= 0) {
        splashN = 0;
        splashLen = int(RATE * between(0.3f, 0.7f));
        splashWait = int(RATE * between(1.5f, 5.0f));
        splashAmp = between(0.02f, 0.05f);
    }

    // Voitures : en sens inverse, ou qui nous doublent sur l'autoroute
    for (int i = 0; i < MIX_COUNT; i++) level[i] += ((i == MIX_HEAT && !options.heating ? 0 : options.volume[i] / 10.0f) - level[i]) * 0.02f;
    traffic(now.tunnel);
    ambient(now);
    const float v = fmaxf(speed, 30.0f) / 3.6f;  // en face, on roule a notre vitesse
    for (Other& other : others) {
        if (!other.on) continue;
        if (other.overtake) {
            // il arrive de derriere, reste un moment a cote puis s'eloigne
            constexpr float GAIN = 6.0f;  // m/s de plus que nous
            const float t = other.n * DT - 4.0f;
            const float k = t / (t < 0 ? 1.8f : 2.6f);
            other.near = 1 / (1 + k * k);
            other.filter = 0.03f + 0.11f * other.near;
            const float doppler = 1 - (GAIN / 340) * t / sqrtf(1 + t * t);
            other.step = 104 * doppler * DT;
            other.shake = 1;
            other.at = GAIN * t;
            if (other.n > RATE * 12) other.on = false;
        } else {
            const float tau = (other.truck ? 14.0f : 8.0f) / (2 * v);
            const float x = (other.n * DT - 1.6f) / tau;
            const float k = x * (x < 0 ? 1.2f : 0.75f);
            other.near = 1 / (1 + k * k);
            other.filter = 0.02f + 0.14f * other.near;  // le souffle s'ouvre au passage
            const float doppler = 1 - (2 * v / 340) * x / sqrtf(1 + x * x);
            other.step = (other.truck ? 48 : 88) * (0.55f + 0.45f * v / 25) * doppler * DT;
            other.shake = other.truck ? 1 + 0.3f * wave(11 * other.n * DT) : 1;
            other.at = (1.6f - other.n * DT) * 2 * v;
            if (other.n > int(RATE * 4.5f)) other.on = false;
        }
    }
    publish();
}

// Le moteur d'une voiture qui passe, avec un peu de souffle au plus pres
float Drive::passing() {
    float total = 0;
    for (Other& c : others) {
        if (!c.on) continue;
        c.n++;
        c.low += c.filter * (white() - c.low);
        c.low2 += c.filter * (c.low - c.low2);
        c.phase += c.step;
        if (c.phase >= 1) c.phase -= 1;
        const float p = c.phase;
        const float motor = wave(p) + 0.8f * wave(2 * p) + 0.55f * wave(3 * p) + 0.35f * wave(4 * p) + 0.2f * wave(6 * p);
        if (c.overtake) {  // roulement et moteur qui durent
            total += (c.low2 * 1.35f * c.near + motor * 0.060f * c.near) * c.power;
        } else {
            const float air = c.low2 * 1.05f * c.near * (0.25f + 0.75f * c.near);
            total += (air + motor * c.shake * (c.truck ? 0.090f : 0.072f) * c.near) * c.power;
        }
    }
    return total;
}

float Drive::wipers() {
    float total = 0;
    if (knockPos >= 0) {
        const int i = int(knockPos);
        if (i + 1 >= KNOCK_SIZE) {
            knockPos = -1;
        } else {
            const float a = KNOCKS[knockSide][i], b = KNOCKS[knockSide][i + 1];
            total += (a + (b - a) * (knockPos - i)) * KNOCK_SCALE;
            knockPos += 0.125f;
        }
    }
    if (wiping) {  // sifflement du moteur d'essuie-glace
        float whine = 0;
        for (int i = 0; i < 5; i++) {
            whinePhase[i] += whineStep[i];
            if (whinePhase[i] >= 1) whinePhase[i] -= 1;
            whine += WHINE_AMP[i] * wave(whinePhase[i]);
        }
        total += whine * 0.001534f;
    }
    return total;
}

// Des gouttes tirees au hasard, qui s'eteignent en quelques millisecondes, sans aucun fond
// continu ; l'orage en ajoute et les grossit
float Drive::rain() {
    const float level = 0.050f * mixRain + 0.078f * mixStorm;
    if (level < 0.0005f) return 0;
    const float more = 1 + 1.5f * mixStorm;

    if (unit() < 180 * DT * more) {
        const float u = unit();
        nearDrop += u * u * u * u * u;  // surtout des petites, quelques grosses
    }
    nearDrop *= 0.985f;
    if (unit() < 126 * DT * more) {
        const float u = unit();
        farDrop += u * u * u;
    }
    farDrop *= 0.99f;

    const float near = nearDrop * white() * RAIN_NEAR_GRAIN;
    farLow += RAIN_FAR_CUT * (farDrop * white() * RAIN_FAR_GRAIN - farLow);

    float y = near + farLow;
    for (int i = 0; i < RAIN_ORDER; i++) y += RAIN_FILTER[i] * rainPast[(rainAt + i) % RAIN_ORDER];
    rainAt = (rainAt + RAIN_ORDER - 1) % RAIN_ORDER;
    rainPast[rainAt] = y;
    rainOut += 0.36f * (y - rainOut);  // etouffee par la carrosserie
    return rainOut * level * 1.05f;
}

const char* ambientFile(int sound) {
    static const char* const FILES[AMBIENT_COUNT] = {"firemen", "ambulance", "police",  "works", "passers",  "horn",
                                                     "scooter", "bells",     "tram",    "birds", "cowbells", "tractor"};
    return sound >= 0 && sound < AMBIENT_COUNT ? FILES[sound] : "";
}

void Drive::soundWrite(const int16_t* samples, int n) {
    const uint32_t at = written;
    for (int i = 0; i < n; i++) ring[(at + i) % RING] = samples[i];
    written = at + n;
}

// Chaque son a ses lieux (pas de vaches sur l'autoroute) et se fait attendre plus ou moins
void Drive::ambient(const Segment& now) {
    if (!ambience || sounding || (soundWait -= BLOCK) > 0) return;
    // poids de chaque son par lieu : ville, campagne, route, autoroute
    static const float WEIGHTS[AMBIENT_COUNT][4] = {
        {0.4f, 0.2f, 0.4f, 1},  // pompiers
        {0.4f, 0.2f, 0.4f, 1},  // ambulance
        {0.4f, 0, 0.4f, 1},     // police
        {1, 0, 1, 0},           // travaux
        {1.5f, 0, 0, 0},        // passants
        {1, 0, 0, 0},           // klaxon
        {1, 0, 0, 0},           // scooter
        {0.6f, 0.6f, 0, 0},     // cloches d'eglise
        {1, 0, 0, 0},           // tramway
        {0, 1.5f, 0, 0},        // oiseaux
        {0, 1, 0, 0},           // cloches de vaches
        {0, 1, 0, 0},           // tracteur
    };
    const bool wet = now.weather == DRIZZLE || now.weather == STORM, slow = speed < 35;
    float weight[AMBIENT_COUNT], sum = 0;
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        float w = now.tunnel || !(options.sounds >> i & 1) ? 0 : WEIGHTS[i][now.context];
        if (wet && (i == BIRDS || i == COWBELLS || i == PASSERS)) w = 0;
        if (!slow && (i == PASSERS || i == TRAM)) w = 0;  // a l'arret ou au pas
        weight[i] = w;
        sum += w;
    }
    // jamais deux fois de suite le meme, sauf si c'est le seul possible ici
    if (lastSound >= 0 && sum > weight[lastSound]) {
        sum -= weight[lastSound];
        weight[lastSound] = 0;
    }
    if (sum <= 0) {
        soundWait = RATE * 5;
        return;
    }
    float pick = unit() * sum;
    int chosen = 0;
    for (int i = 0; i < AMBIENT_COUNT; i++) {
        if (weight[i] <= 0) continue;
        chosen = i;
        if ((pick -= weight[i]) <= 0) break;
    }
    lastSound = chosen;
    sounding = true;
    soundDone = false;
    played = written.load();  // l'application ne lit plus rien a ce moment
    asked = chosen;
    askedNumber++;
}

float Drive::ambientSample() {
    if (!sounding) return 0;
    const bool done = soundDone;  // lu avant "written" : rien ne se perd a la fin
    const uint32_t at = played;
    if (at != written) {
        const float value = ring[at % RING] * (0.7f / 26000);  // 3 dB sous le fichier, comme le fond
        played = at + 1;
        return value;
    }
    if (done) {
        // le temps avant le suivant, selon le lieu : ville, campagne, route, autoroute
        static const float FROM[] = {20, 40, 60, 120}, TO[] = {60, 100, 150, 300};
        const int context = trip[index].context;
        soundWait = int(RATE * between(FROM[context], TO[context]));
        sounding = false;
    }
    return 0;
}

float Drive::render() {
    if (--tick <= 0) {
        tick = BLOCK;
        control();
    }
    rpm += (rpmTarget - rpm) * (DT / 0.28f);
    load += (loadTarget - load) * (DT / 0.08f);

    // Bruits de fond partages (air, orage)
    soft += 0.16f * (white() - soft);
    brown = (brown + 0.02f * white()) * (1 / 1.02f);

    const float engine = voice.run(options.vehicle, rpm, load);

    // Tunnel : resonance, plus de roulement
    float inside = engine * level[MIX_ENGINE];
    const float delayed = echo[echoAt];
    echo[echoAt] = inside + delayed * 0.55f;
    if (++echoAt >= ECHO) echoAt = 0;
    inside += delayed * 0.75f * mixTunnel;

    // Meteo
    float sky = 0;
    if (mixWind > 0.001f) {
        windF += (windTarget - windF) * 0.00008f;
        windLow += windF * windBand;
        windBand += windF * (white() - windLow - 0.35f * windBand);
        sky += windBand * (0.12f + windF) * 0.5f * mixWind * level[MIX_WIND];
    }
    if (mixStorm > 0.001f) {
        strike *= 0.99996f;
        thunder += (strike - thunder) * 0.0006f;
        sky += brown * 3.5f * thunder * 0.9f * mixStorm * level[MIX_STORM];
    }
    sky += passing() * level[MIX_CARS];
    const float drop = white();
    splashLow += 0.35f * (drop - splashLow);
    sky += (drop - splashLow) * splashEnv * level[MIX_WIPERS];

    // Les parois : ce qui vient de dehors perd ses aigus
    shellA += 0.38f * (sky - shellA);
    shellB += 0.38f * (shellA - shellB);
    sky = shellB * 1.15f;

    // Clignotant : tic, tac
    float cabin = wipers() * level[MIX_WIPERS];
    if (blink) {
        const int half = int(RATE * 0.37f);
        if (blinkT % half == 0) {
            clickEnv = 0.16f;
            clickPhase = 0;
            clickStep = ((blinkT / half) % 2 ? 1150 : 1500) * DT;
        }
        blinkT++;
    } else {
        blinkT = 0;
    }
    if (clickEnv > 0.001f) {
        clickPhase += clickStep;
        if (clickPhase >= 1) clickPhase -= 1;
        cabin += wave(clickPhase) * clickEnv * level[MIX_BLINKER];
        clickEnv *= 0.98895f;
    }
    swell += (white() - swell) * 0.0004f;                       // le souffle ondule a peine
    const float heater = fanLow.run(fanHigh.run(white())) * HEAT_GAIN * level[MIX_HEAT] * (1 + 4 * swell);
    const float outside = sky + rain() * level[MIX_RAIN] * (32768.0f / 26000) + ambientSample() * level[MIX_AMBIENT];
    return heater + inside + outside * (1 - mixTunnel) + cabin;
}

}  // namespace car

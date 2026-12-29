#pragma once
#include <math.h>
#include <stdint.h>

// Le moteur de chaque vehicule, calcule echantillon par echantillon. Il suit le regime et la charge de la
// conduite, adoucis et ramenes a la plage du vehicule. Sans Arduino : se compile aussi sur PC.
namespace car {

enum Vehicle : int { BERLINE, BREAK, MOTO, CAMION, VEHICLE_COUNT };

class Voice {
public:
    void begin(int rate, const float* sine512) {
        rate_ = rate;
        sine_ = sine512;
        highPass(cut_, 70);
        lowPass(air1_, 900);
        highPass(air0_, 250);
        lowPass(body_, 900);
        lowPass(dirt_, 1800);
        lowPass(grit1_, 1800);
        highPass(grit0_, 500);
        lowPass(velvet_, 1800);
        lowPass(truck_, 1300);
        lowPass(room_, 1200);
        highPass(brake0_, 900);
        lowPass(brake1_, 4000);
        resonator(moto_[0], 140, 60, 6);
        resonator(moto_[1], 310, 90, 5);
        resonator(moto_[2], 700, 300, 1.2f);
        resonator(big_[0], 90, 50, 5);
        resonator(big_[1], 180, 70, 5);
        resonator(big_[2], 360, 140, 2.8f);
        resonator(big_[3], 750, 300, 0.8f);
    }

    // "pschh" des freins a air du camion
    void brake() {
        hiss_ = 1;
        hissRise_ = 0;
    }

    // rpm et load : ceux de la boite de vitesses (850 au ralenti, environ 2800 au passage)
    float run(int vehicle, float rpm, float load) {
        struct Range {
            float idle, stretch, tau, loadTau, gain;
        };
        static const Range RANGES[VEHICLE_COUNT] = {
            {750, 0.75f, 0.35f, 0.5f, 0.1030f},   // berline : montees lentes, croisiere basse
            {850, 1.15f, 0.12f, 0.15f, 0.1181f},  // break : plus vif, plus haut dans les tours
            {750, 0.75f, 0.35f, 0.5f, 0.0156f},   // moto
            {650, 0.55f, 0.55f, 0.6f, 0.0069f},   // camion : tres lent
        };
        const Range& range = RANGES[vehicle];
        const float dt = 1.0f / rate_;
        if (rpm_ <= 0) rpm_ = range.idle;
        rpm_ += (range.idle + (rpm - 850) * range.stretch - rpm_) * (dt / range.tau);
        load_ += (load - load_) * (dt / range.loadTau);

        const float tremble = wobble(tremble_, 0.0026f);  // environ 9 Hz
        crank_ += rpm_ / 60 * dt * (1 + 0.004f * wobble(speedy_, 0.0017f));
        if (crank_ >= 2) crank_ -= 2;

        float y;
        if (vehicle == MOTO) {
            y = motorbike();
        } else if (vehicle == CAMION) {
            y = lorry();
        } else {
            y = saloon(tremble);
        }
        // un peu d'habitacle autour
        delay_[at_] = y;
        const float back = 0.35f * past(11) + 0.28f * past(17) + 0.2f * past(29) + 0.14f * past(41);
        at_ = (at_ + 1) % DELAY;
        y = cut_.run(y + room_.run(back) * 0.6f) * range.gain;
        return y;
    }

private:
    struct Filter {  // second ordre
        float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        float run(float x) {
            const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            return y;
        }
    };

    static constexpr int DELAY = 1024;  // 46 ms
    int rate_ = 22050;
    const float* sine_ = nullptr;
    float rpm_ = 0, load_ = 0.25f, crank_ = 0, tremble_ = 0, speedy_ = 0, grain_ = 0, hiss_ = 0, hissRise_ = 0;
    uint32_t seed_ = 0x2545F491;
    Filter cut_, air0_, air1_, body_, dirt_, velvet_, grit0_, grit1_, truck_, room_, brake0_, brake1_;
    Filter moto_[3], big_[4];
    float delay_[DELAY] = {0};
    int at_ = 0;

    float noise() {  // -1 a 1
        seed_ ^= seed_ << 13;
        seed_ ^= seed_ >> 17;
        seed_ ^= seed_ << 5;
        return int32_t(seed_) * (1.0f / 2147483648.0f);
    }
    // bruit lent, d'ecart type 1
    float wobble(float& state, float k) {
        state += k * (noise() - state);
        return state * sqrtf(3 * (2 - k) / k);
    }
    float sine(float turns) const {  // turns >= 0
        const float x = (turns - int(turns)) * 512.0f;
        const int i = int(x);
        return sine_[i] + (sine_[i + 1] - sine_[i]) * (x - i);
    }
    float past(int ms) const { return delay_[(at_ + DELAY - ms * rate_ / 1000) % DELAY]; }

    void pass(Filter& f, float hz, bool high) {
        const float w = 6.2831853f * hz / rate_, c = cosf(w), alpha = sinf(w) * 0.7071f, a0 = 1 + alpha;
        f.b0 = (high ? 1 + c : 1 - c) / 2 / a0;
        f.b1 = (high ? -(1 + c) : 1 - c) / a0;
        f.b2 = f.b0;
        f.a1 = -2 * c / a0;
        f.a2 = (1 - alpha) / a0;
    }
    void lowPass(Filter& f, float hz) { pass(f, hz, false); }
    void highPass(Filter& f, float hz) { pass(f, hz, true); }
    void resonator(Filter& f, float hz, float width, float gain) {
        const float p = expf(-3.1415927f * width / rate_);
        f.b0 = (1 - p) * gain;
        f.a1 = -2 * p * cosf(6.2831853f * hz / rate_);
        f.a2 = p * p;
    }

    // Six cylindres feutre (berline et break) : des harmoniques rondes et un leger souffle d'admission
    float saloon(float tremble) {
        const float c = crank_, w = 1 + 0.15f * 0.15915f * tremble;  // phases en tours, toujours positives
        const float y = 0.25f * sine(1.5f * c + w) + sine(3 * c + w + 0.048f) + 0.22f * sine(4.5f * c + w + 0.159f) +
                        0.42f * sine(6 * c + w + 0.318f) + 0.16f * sine(9 * c + w + 0.08f) +
                        0.07f * sine(12 * c + w + 0.239f);
        const float air = air1_.run(air0_.run(noise())) * (0.25f + 0.5f * load_) * (1 + 0.5f * sine(3 * c));
        return body_.run(y * (0.55f + 0.45f * load_) + air * 0.5f);
    }

    // Bicylindre : deux allumages rapproches puis une pause
    float motorbike() {
        const bool first = crank_ < 0.78f;
        const float ph = first ? crank_ : crank_ - 0.78f;
        const float env = expf(-ph * 9) * (1 - expf(-ph * 70)) * (first ? 1.0f : 0.85f);
        float y = 0;
        for (Filter& f : moto_) y += f.run(env);
        y += dirt_.run(noise()) * env * 0.6f;
        return velvet_.run(y) * (0.6f + 0.4f * load_);
    }

    // Gros diesel : des detonations lentes et inegales, et les freins a air
    float lorry() {
        static const float CYLINDER[5] = {1, 0.7f, 0.95f, 0.65f, 0.85f};
        const float pos = crank_ * 2.5f;
        const int k = int(pos);
        const float ph = pos - k;
        const float p = CYLINDER[k % 5] * expf(-ph * 3.6f) * (1 - expf(-ph * 60)) * (1 + 0.1f * wobble(grain_, 0.004f));
        float y = 0;
        for (Filter& f : big_) y += f.run(p);
        y += grit1_.run(grit0_.run(noise())) * p * 0.3f;
        y = truck_.run(y) * (0.65f + 0.35f * load_);
        if (hiss_ > 0.001f) {
            hissRise_ = fminf(1.0f, hissRise_ + 50.0f / rate_);
            y += brake1_.run(brake0_.run(noise())) * hiss_ * hissRise_ * 0.55f;
            hiss_ *= 0.999796f;  // exp(-4,5 t)
        }
        return y;
    }
};

}  // namespace car

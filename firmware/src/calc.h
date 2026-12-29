// Evaluation d'une expression : + - * / ^ %, parentheses, "r" (racine) et "A"
// (dernier resultat). Aucune dependance Arduino.
#pragma once

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string>

namespace Calc {

class Parser {
public:
    Parser(const std::string& text, double answer) : at(text.c_str()), ans(answer) {}

    bool run(double& result) {
        result = sum();
        return ok && !*at && isfinite(result);
    }

private:
    const char* at;
    double ans;
    bool ok = true;
    int depth = 0;

    bool take(char c) {
        if (*at != c) return false;
        at++;
        return true;
    }
    double sum() {
        double value = product();
        while (ok) {
            if (take('+')) value += product();
            else if (take('-')) value -= product();
            else break;
        }
        return value;
    }
    double product() {
        double value = unary();
        while (ok) {
            if (take('*')) value *= unary();
            else if (take('/')) value /= unary();
            else if (*at == '(' || *at == 'r' || *at == 'A') value *= unary();  // 2(3+1)
            else break;
        }
        return value;
    }
    double unary() {
        if (++depth > 40) ok = false;  // la pile n'est pas grande
        double value = 0;
        if (!ok) value = 0;
        else if (take('-')) value = -unary();
        else if (take('+')) value = unary();
        else {
            value = postfix();
            if (take('^')) value = pow(value, unary());
        }
        depth--;
        return value;
    }
    double postfix() {
        double value = primary();
        while (take('%')) value /= 100;
        return value;
    }
    double primary() {
        if (take('(')) {
            const double value = sum();
            if (!take(')') && *at) ok = false;  // la derniere peut manquer
            return value;
        }
        if (take('r')) return sqrt(unary());
        if (take('A')) return ans;
        if (isdigit((unsigned char)*at) || *at == '.') {
            const char* start = at;
            while (isdigit((unsigned char)*at) || *at == '.') at++;
            const std::string digits(start, at);
            char* end = nullptr;
            const double value = strtod(digits.c_str(), &end);
            if (*end || end == digits.c_str()) ok = false;  // "1.2.3", "."
            return value;
        }
        ok = false;
        return 0;
    }
};

}  // namespace Calc

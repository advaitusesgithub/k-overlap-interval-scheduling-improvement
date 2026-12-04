// gen.cpp : instance generator CLI
// gen --n 100 [--density 4 | --horizon 200] [--maxlen 10] [--maxw 100] [--seed 1] [--out file.csv]
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include "generator.h"

int main(int argc, char** argv) {
    std::map<std::string, std::string> a;
    for (int i = 1; i + 1 < argc; i += 2) a[argv[i]] = argv[i + 1];
    if (!a.count("--n")) {
        std::cerr << "usage: gen --n <int> [--density <x> | --horizon <int>] [--maxlen <int>] "
                     "[--maxw <int>] [--seed <int>] [--out <file.csv>]\n";
        return 2;
    }
    GenParams p;
    try {
        p.n = std::stoi(a["--n"]);
        if (a.count("--maxlen")) p.maxLen = std::stoll(a["--maxlen"]);
        if (a.count("--maxw")) p.maxW = std::stoll(a["--maxw"]);
        if (a.count("--seed")) p.seed = std::stoull(a["--seed"]);
        if (a.count("--horizon")) p.horizon = std::stoll(a["--horizon"]);
        else if (a.count("--density")) p.horizon = horizonForDensity(p.n, std::stod(a["--density"]), p.maxLen);
        else p.horizon = horizonForDensity(p.n, 4.0, p.maxLen);
    } catch (...) { std::cerr << "invalid numeric argument\n"; return 2; }
    if (p.n < 0 || p.maxLen < 1 || p.maxW < 1 || p.horizon < 1) { std::cerr << "invalid parameter range\n"; return 2; }
    auto v = generate(p);
    if (a.count("--out")) {
        std::ofstream f(a["--out"]);
        if (!f) { std::cerr << "cannot write " << a["--out"] << "\n"; return 1; }
        writeCSV(f, v);
    } else writeCSV(std::cout, v);
    return 0;
}

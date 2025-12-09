#include <bits/stdc++.h>
#ifdef _MSC_VER
  #include <intrin.h>
#else
  #include <x86intrin.h>
#endif


int main() {
    const double CPU_FREQ = 2.6e9;
    int iter = 100000;
    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < iter; ++i) {}

    auto end = std::chrono::high_resolution_clock::now();

    long long chrono_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();
    uint64_t t1 = __rdtsc();

    for (int i = 0; i < iter; ++i) {}


    uint64_t t2 = __rdtsc();


    uint64_t cycles = t2 - t1;


    double rdtsc_ns = double(cycles) * (1e9 / double(CPU_FREQ));

    std::cout << "RDTSC: " << rdtsc_ns << " ns\n";
    std::cout << "chrono: " << chrono_ns << " ns\n";

    return 0;
}




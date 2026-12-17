#include "../../src/graphics/niche/TessaUI/Text/T9Engine.cpp"
#include "../../src/graphics/niche/TessaUI/Text/T9UserDict.cpp"

#include <chrono>
#include <cstdio>

int main()
{
    using namespace NicheGraphics::TessaUI::T9;
    T9Engine engine;
    constexpr size_t iterations = 10000;
    size_t suggestionCount = 0;
    const auto start = std::chrono::steady_clock::now();
    for (size_t i = 0; i < iterations; ++i)
        suggestionCount += engine.suggest("2").size();
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
    std::printf("T9 suggest(\"2\"): %lld us / %zu calls, %zu suggestions\n", static_cast<long long>(elapsed), iterations,
                suggestionCount);
    return suggestionCount == 0 ? 1 : 0;
}

#include "ui/ChatRules.h"
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {
#define Check(ok) do { if (!(ok)) { std::fprintf(stderr, "linea %d: %s\n", __LINE__, #ok); std::exit(1); } } while (0)

std::string Repeat(const char* text, int count)
{
    std::string out;
    while (count-- > 0) out += text;
    return out;
}

void Length()
{
    using ChatRules::Fits;
    Check(Fits(Repeat("a", 120)) && !Fits(Repeat("a", 121)));
    Check(Fits(Repeat(u8"\u00E1", 99)) && !Fits(Repeat(u8"\u00E1", 100)));   // 198 y 200 bytes
    Check(Fits(Repeat("a", 79) + Repeat(u8"\u00F1", 41) ) && !Fits(Repeat("a", 80) + Repeat(u8"\u00F1", 41)));
    const char* const family = u8"\U0001F468\u200D\U0001F469\u200D\U0001F467";   // una letra de 18 bytes
    Check(Fits(Repeat(family, 11)) && !Fits(Repeat(family, 12)));
    Check(Fits(Repeat("a", 119) + family) && !Fits(Repeat("a", 120) + family));
}

void Incoming()
{
    std::string text = u8"hola\n\r\tAdmin: \u00E1\u0085b\u2028c\u2029\U0001F600\u20AC";
    const std::size_t size = text.size();
    ChatRules::OneLine(&text[0]);
    Check(text.size() == size && text == u8"hola   Admin: \u00E1  b   c   \U0001F600\u20AC");
}

int Burst(ChatRules::Brake& brake, std::uint32_t now, int tries)
{
    int sent = 0;
    while (tries-- > 0) sent += brake.Take(now);
    return sent;
}

void Pace()
{
    constexpr std::uint32_t Every = ChatRules::Brake::EveryMs;
    for (const std::uint32_t start : { 0u, 5'000u, 0xFFFFFF00u }) {   // el reloj de 32 bits da la vuelta
        ChatRules::Brake brake;
        Check(Burst(brake, start, 12) == 10);
        Check(Burst(brake, start + Every - 1, 3) == 0);
        Check(Burst(brake, start + Every, 3) == 1);
        Check(Burst(brake, start + 3 * Every + 500, 5) == 2);
        Check(Burst(brake, start + 4 * Every, 5) == 1);   // los 500 ms no se pierden
        Check(Burst(brake, start + 100 * Every, 50) == 10);
    }
    ChatRules::Brake steady;
    for (int line = 0; line < 200; ++line) Check(steady.Take(line * Every));
}
}

int main()
{
    Length();
    Incoming();
    Pace();
    std::puts("ChatRules: largo y freno correctos");
}

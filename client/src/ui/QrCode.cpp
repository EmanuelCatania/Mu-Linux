#include "stdafx.h"
#include "ui/QrCode.h"

#include <cstdlib>

namespace QrCode {
namespace {

constexpr int DataCodewords = 108;
constexpr int EccCodewords = 26;
constexpr int Alignment = 30;        // centro del patrón de alineación de la versión 5

// Producto en GF(2^8) con el polinomio 0x11D.
std::uint8_t Multiply(std::uint8_t x, std::uint8_t y)
{
    int z = 0;
    for (int i = 7; i >= 0; i--) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((y >> i) & 1) * x;
    }
    return (std::uint8_t)z;
}

// Resto de dividir los datos por el polinomio generador de Reed-Solomon.
void Remainder(const std::vector<std::uint8_t>& data, std::uint8_t out[EccCodewords])
{
    std::uint8_t divisor[EccCodewords] = {};
    divisor[EccCodewords - 1] = 1;
    std::uint8_t root = 1;
    for (int i = 0; i < EccCodewords; i++) {
        for (int j = 0; j < EccCodewords; j++) {
            divisor[j] = Multiply(divisor[j], root);
            if (j + 1 < EccCodewords) divisor[j] ^= divisor[j + 1];
        }
        root = Multiply(root, 2);
    }
    for (int i = 0; i < EccCodewords; i++) out[i] = 0;
    for (std::uint8_t value : data) {
        const std::uint8_t factor = (std::uint8_t)(value ^ out[0]);
        for (int i = 0; i + 1 < EccCodewords; i++) out[i] = out[i + 1];
        out[EccCodewords - 1] = 0;
        for (int i = 0; i < EccCodewords; i++) out[i] ^= Multiply(divisor[i], factor);
    }
}

struct Grid {
    std::uint8_t module[Size][Size] = {};
    std::uint8_t function[Size][Size] = {};   // patrones fijos: los datos no pasan por ahí

    void Set(int x, int y, bool dark)
    {
        module[y][x] = dark ? 1 : 0;
        function[y][x] = 1;
    }

    void Finder(int cx, int cy)
    {
        for (int dy = -4; dy <= 4; dy++) {
            for (int dx = -4; dx <= 4; dx++) {
                const int x = cx + dx, y = cy + dy;
                if (x < 0 || x >= Size || y < 0 || y >= Size) continue;
                const int distance = (std::max)(std::abs(dx), std::abs(dy));
                Set(x, y, distance != 2 && distance != 4);
            }
        }
    }

    // Los 15 bits de formato: nivel L y la máscara, con su código BCH.
    void Format(int mask)
    {
        const int data = (1 << 3) | mask;
        int rem = data;
        for (int i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
        const int bits = ((data << 10) | rem) ^ 0x5412;
        auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };
        for (int i = 0; i <= 5; i++) Set(8, i, bit(i));
        Set(8, 7, bit(6));
        Set(8, 8, bit(7));
        Set(7, 8, bit(8));
        for (int i = 9; i < 15; i++) Set(14 - i, 8, bit(i));
        for (int i = 0; i < 8; i++) Set(Size - 1 - i, 8, bit(i));
        for (int i = 8; i < 15; i++) Set(8, Size - 15 + i, bit(i));
        Set(8, Size - 8, true);
    }

    static bool Masked(int mask, int x, int y)
    {
        switch (mask) {
        case 0: return (x + y) % 2 == 0;
        case 1: return y % 2 == 0;
        case 2: return x % 3 == 0;
        case 3: return (x + y) % 3 == 0;
        case 4: return (x / 3 + y / 2) % 2 == 0;
        case 5: return x * y % 2 + x * y % 3 == 0;
        case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
        default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
        }
    }

    void ApplyMask(int mask)
    {
        for (int y = 0; y < Size; y++)
            for (int x = 0; x < Size; x++)
                if (!function[y][x] && Masked(mask, x, y)) module[y][x] ^= 1;
    }

    // Qué tan difícil de leer queda: corridas largas del mismo color y
    // bloques de 2x2.  Se elige la máscara que menos suma.
    int Penalty() const
    {
        int penalty = 0;
        for (int line = 0; line < Size; line++) {
            for (int axis = 0; axis < 2; axis++) {
                int run = 1;
                for (int i = 1; i < Size; i++) {
                    const std::uint8_t now = axis ? module[i][line] : module[line][i];
                    const std::uint8_t before = axis ? module[i - 1][line] : module[line][i - 1];
                    if (now != before) { run = 1; continue; }
                    run++;
                    if (run == 5) penalty += 3;
                    else if (run > 5) penalty += 1;
                }
            }
        }
        for (int y = 0; y + 1 < Size; y++)
            for (int x = 0; x + 1 < Size; x++)
                if (module[y][x] == module[y][x + 1] && module[y][x] == module[y + 1][x] && module[y][x] == module[y + 1][x + 1])
                    penalty += 3;
        return penalty;
    }
};

} // namespace

bool Encode(const std::string& text, std::vector<std::uint8_t>& modules)
{
    if (text.size() > (size_t)MaxBytes) return false;

    // Los datos: modo byte, largo, el texto, el cierre y el relleno.
    std::vector<std::uint8_t> bits;
    auto put = [&bits](unsigned value, int count) {
        for (int i = count - 1; i >= 0; i--) bits.push_back((std::uint8_t)((value >> i) & 1));
    };
    put(4, 4);
    put((unsigned)text.size(), 8);
    for (unsigned char c : text) put(c, 8);
    put(0, (std::min)(4, DataCodewords * 8 - (int)bits.size()));
    while (bits.size() % 8) bits.push_back(0);

    std::vector<std::uint8_t> codewords;
    for (size_t i = 0; i < bits.size(); i += 8) {
        unsigned value = 0;
        for (int j = 0; j < 8; j++) value = (value << 1) | bits[i + j];
        codewords.push_back((std::uint8_t)value);
    }
    for (std::uint8_t pad = 0xEC; (int)codewords.size() < DataCodewords; pad ^= 0xEC ^ 0x11) codewords.push_back(pad);

    std::uint8_t ecc[EccCodewords];
    Remainder(codewords, ecc);
    codewords.insert(codewords.end(), ecc, ecc + EccCodewords);

    Grid grid;
    for (int i = 0; i < Size; i++) {
        grid.Set(6, i, i % 2 == 0);
        grid.Set(i, 6, i % 2 == 0);
    }
    grid.Finder(3, 3);
    grid.Finder(Size - 4, 3);
    grid.Finder(3, Size - 4);
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
            grid.Set(Alignment + dx, Alignment + dy, (std::max)(std::abs(dx), std::abs(dy)) != 1);
    grid.Format(0);

    // Los datos suben y bajan en zigzag por columnas de a dos, de derecha a
    // izquierda, salteando la columna de sincronismo.
    const int total = (int)codewords.size() * 8;
    int at = 0;
    for (int right = Size - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < Size; vert++) {
            for (int j = 0; j < 2; j++) {
                const int x = right - j;
                const bool upward = ((right + 1) & 2) == 0;
                const int y = upward ? Size - 1 - vert : vert;
                if (grid.function[y][x] || at >= total) continue;
                grid.module[y][x] = (std::uint8_t)((codewords[at >> 3] >> (7 - (at & 7))) & 1);
                at++;
            }
        }
    }
    if (at != total) return false;

    int best = 0, bestPenalty = -1;
    for (int mask = 0; mask < 8; mask++) {
        grid.ApplyMask(mask);
        grid.Format(mask);
        const int penalty = grid.Penalty();
        if (bestPenalty < 0 || penalty < bestPenalty) { bestPenalty = penalty; best = mask; }
        grid.ApplyMask(mask);
    }
    grid.ApplyMask(best);
    grid.Format(best);

    modules.assign((size_t)Size * Size, 0);
    for (int y = 0; y < Size; y++)
        for (int x = 0; x < Size; x++)
            modules[(size_t)y * Size + x] = grid.module[y][x];
    return true;
}

} // namespace QrCode

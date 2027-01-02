#include "ui/ChatRules.h"
#include "render/text/TextCore.h"
#include <cstring>

namespace ChatRules {
bool Fits(std::string_view line)
{
    return line.size() <= (std::size_t)MaxBytes && TextEngine::ClusterCount(line) <= (std::size_t)MaxLetters;
}

void OneLine(char* text)
{
    for (char* at = text; *at; ++at) {
        if ((unsigned char)*at < 0x20) *at = ' ';
        for (const std::string_view jump : { "\xC2\x85", "\xE2\x80\xA8", "\xE2\x80\xA9" })
            if (std::string_view(at).substr(0, jump.size()) == jump) std::memset(at, ' ', jump.size());
    }
}

bool Brake::Take(std::uint32_t nowMs)
{
    const std::uint32_t gained = (nowMs - m_Since) / EveryMs;
    if (gained >= Saved - m_Saved) {
        m_Saved = Saved;
        m_Since = nowMs;
    } else {
        m_Saved += gained;
        m_Since += gained * EveryMs;
    }
    if (m_Saved == 0) return false;
    --m_Saved;
    return true;
}
}

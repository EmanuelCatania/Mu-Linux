#include "stdafx.h"
#include "ui/Cover.h"
#include "ui/SkinWindow.h"
#include "ui/FriendWindow.h"
#include "ui/AccountWindow.h"
#include "ui/DuelWindow.h"
#include "render/Gfx.h"
#include "app/core/Window.h"

#include <algorithm>

namespace Ui::Cover {
namespace {

// `from` menos `cut`: hasta cuatro franjas.
void Subtract(std::vector<Area>& out, const Area& from, const Area& cut)
{
    const int x0 = (std::max)(from.x, cut.x), y0 = (std::max)(from.y, cut.y);
    const int x1 = (std::min)(from.x + from.w, cut.x + cut.w), y1 = (std::min)(from.y + from.h, cut.y + cut.h);
    if (x0 >= x1 || y0 >= y1) { out.push_back(from); return; }
    if (y0 > from.y) out.push_back({ from.x, from.y, from.w, y0 - from.y });
    if (y1 < from.y + from.h) out.push_back({ from.x, y1, from.w, from.y + from.h - y1 });
    if (x0 > from.x) out.push_back({ from.x, y0, x0 - from.x, y1 - y0 });
    if (x1 < from.x + from.w) out.push_back({ x1, y0, from.x + from.w - x1, y1 - y0 });
}

}

std::vector<Area> Visible(const Area& area, const std::vector<Area>& covers)
{
    std::vector<Area> pieces{ area }, next;
    for (const Area& cover : covers) {
        next.clear();
        for (const Area& piece : pieces) Subtract(next, piece, cover);
        pieces.swap(next);
    }
    return pieces;
}

void Clip(const Area& area)
{
    const int screenH = (int)gWindow.GetHeight();
    const int left = gWindow.PixelFromUiX(area.x), right = gWindow.PixelFromUiX(area.x + area.w);
    const int top = screenH * area.y / 480, bottom = screenH * (area.y + area.h) / 480;
    Gfx::Clip(left, screenH - bottom, right - left, bottom - top);
}

std::vector<Area> Floating()
{
    std::vector<Area> covers;
    SkinWindow::Covers(covers);
    FriendWindow::Covers(covers);
    Area area{};
    if (AccountWindow::Area(area.x, area.y, area.w, area.h)) covers.push_back(area);
    if (DuelWindow::Area(area.x, area.y, area.w, area.h)) covers.push_back(area);
    return covers;
}

}

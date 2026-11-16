#include "../SimpleGame/PortableFont.h"

int main()
{
    render::PortableFont font;
    if (!font.Initialize())
    {
        return 1;
    }
    std::vector<unsigned char> first;
    std::vector<unsigned char> second;
    int w = 0, h = 0;
    if (!font.Rasterize(L"한", false, w, h, first) || first.size() != size_t(w) * h * 4)
    {
        return 2;
    }
    bool ink = false, background = false;
    for (size_t i = 3; i < first.size(); i += 4)
    {
        ink |= first[i] > 0;
        background |= first[i] == 0;
    }
    if (!ink || !background || !font.Rasterize(L"글", false, w, h, second) || first == second)
    {
        return 3;
    }
    if (!font.Rasterize(L"안전구역 1 · 도플갱어", true, w, h, second) || w < 22 || h < 22)
    {
        return 4;
    }
    return 0;
}

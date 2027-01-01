#include "common.h"
#include <algorithm>
#include <string.h>
#include <nds/arm9/cache.h>
#include <libtwl/dma/dmaNitro.h>
#include <libtwl/gfx/gfxStatus.h>
#include <libtwl/mem/memVram.h>
#include "core/math/Rectangle.h"
#include "gui/Gx.h"
#include "gui/GraphicsContext.h"
#include "gui/VramContext.h"
#include "gui/views/View.h"
#include "themes/ITheme.h"
#include "CustomSelector.h"

/// @brief Width and height of the corner textures.
#define CORNER_SIZE         32

/// @brief Size of one animation frame, which is an A5I3 texture.
#define FRAME_SIZE          (CORNER_SIZE * CORNER_SIZE)
#define MAX_FRAMES          32

/// @brief Number of screen refreshes that each animation frame is shown.
#define FRAME_DURATION      2

/// @brief Distance between the outside of the texture and the edge of the item.
#define OUTER_SIZE          10

/// @brief Frames without movement after which the list has stopped scrolling.
#define SCROLL_END_FRAMES   4

/// @brief Translucent polygons with the same id do not blend with each other.
#define POLYGON_ID          3
#define GLOW_POLYGON_ID     4

/// @brief The 3D engine starts to read the textures for the next frame after this line.
#define VBLANK_END_LINE     213

/// @brief Opacity of the glow for each frame since it appeared.
static const u8 sGlowAlpha[] = { 31, 27, 24, 20, 17, 15, 12, 10, 8, 7, 5, 4, 3, 2, 2, 1, 1 };

static u32 uploadTexture(const VramContext& vramContext, const void* texture)
{
    const auto vramManager = vramContext.GetTexVramManager();
    const u32 vramOffset = vramManager->Alloc(FRAME_SIZE);
    mem_setVramDMapping(MEM_VRAM_D_LCDC);
    memcpy((void*)vramManager->GetVramAddress(vramOffset), texture, FRAME_SIZE);
    mem_setVramDMapping(MEM_VRAM_D_TEX_SLOT_0);
    return vramOffset;
}

void CustomSelector::LoadResources(const ITheme& theme, const VramContext& vramContext)
{
    const auto file = std::make_unique<File>();
    if (!theme.OpenThemeFile(*file, "selector.bin"))
    {
        return;
    }

    const u32 frameCount = std::min<u32>(file->GetSize() / FRAME_SIZE, MAX_FRAMES);
    auto frames = std::unique_ptr<u8[]>(new(cache_align) u8[frameCount * FRAME_SIZE]);
    u16 palette[8];
    if (frameCount == 0 || !file->ReadExact(frames.get(), frameCount * FRAME_SIZE) ||
        !theme.OpenThemeFile(*file, "selectorPltt.bin") || !file->ReadExact(palette, sizeof(palette)))
    {
        return;
    }

    const auto plttVramManager = vramContext.GetTexPlttVramManager();
    _plttVramOffset = plttVramManager->Alloc(sizeof(palette));
    mem_setVramEMapping(MEM_VRAM_E_LCDC);
    memcpy((void*)plttVramManager->GetVramAddress(_plttVramOffset), palette, sizeof(palette));
    mem_setVramEMapping(MEM_VRAM_E_TEX_PLTT_SLOT_0123);

    // Only the current frame is kept in vram
    _texVramOffset = uploadTexture(vramContext, frames.get());
    DC_FlushRange(frames.get(), frameCount * FRAME_SIZE);
    _frames = std::move(frames);
    _frameCount = frameCount;

    const auto glow = std::make_unique<u8[]>(FRAME_SIZE);
    if (theme.OpenThemeFile(*file, "selectorGlow.bin") && file->ReadExact(glow.get(), FRAME_SIZE))
    {
        _glowTexVramOffset = uploadTexture(vramContext, glow.get());
        _hasGlow = true;
    }
}

void CustomSelector::TrackItem(const View& item)
{
    if (item.IsFocused())
    {
        const auto position = item.GetPosition();
        if (_item != &item)
        {
            MoveToItem(item);
        }
        else if (position.x != _itemPosition.x || position.y != _itemPosition.y)
        {
            _framesWithoutScroll = 0;
        }
        else if (++_framesWithoutScroll >= SCROLL_END_FRAMES)
        {
            _isWaitingForScroll = false;
        }

        _itemPosition = position;
        if (!_isWaitingForScroll)
        {
            _selectorPosition = position;
        }
        _framesWithoutFocus = 0;
    }
    else if (_item == &item)
    {
        // Without another focused item this frame, the focus went elsewhere, such as the toolbar
        _itemPosition = item.GetPosition();
        if (++_framesWithoutFocus > 1)
        {
            _item = nullptr;
        }
    }
}

void CustomSelector::ForgetItem(const View& item)
{
    if (_item == &item)
    {
        _item = nullptr;
    }
}

void CustomSelector::MoveToItem(const View& item)
{
    if (_item && _list == item.GetParent())
    {
        const auto position = item.GetPosition();
        const Point offset(_itemPosition.x - position.x, _itemPosition.y - position.y);
        for (auto& glow : _glows)
        {
            glow.offset = Point(glow.offset.x + offset.x, glow.offset.y + offset.y);
        }
        _glows[_nextGlow].offset = offset;
        _glows[_nextGlow].frame = 0;
        _nextGlow = (_nextGlow + 1) % GLOW_COUNT;
        _isWaitingForScroll = !Rectangle(0, 0, 256, 192).Contains(item.GetBounds());
    }
    else
    {
        for (auto& glow : _glows)
        {
            glow.frame = UINT32_MAX;
        }
        _isWaitingForScroll = false;
    }
    _framesWithoutScroll = 0;
    _item = &item;
    _list = item.GetParent();
}

void CustomSelector::VBlank()
{
    const u32 frame = _time / FRAME_DURATION;
    if (frame == _uploadedFrame || gfx_getVCount() >= VBLANK_END_LINE)
    {
        return;
    }

    const auto vramDMapping = mem_getVramDMapping();
    mem_setVramDMapping(MEM_VRAM_D_LCDC);
    dma_ntrCopy32(3, _frames.get() + frame * FRAME_SIZE, (u8*)0x6860000 + _texVramOffset, FRAME_SIZE);
    mem_setVramDMapping(vramDMapping);
    _uploadedFrame = frame;
}

void CustomSelector::Draw(GraphicsContext& graphicsContext, const View& item, int width, int height, int z)
{
    TrackItem(item);
    if (_frameCount == 0 || !item.IsFocused())
    {
        return;
    }

    for (u32 i = 0; _hasGlow && i < GLOW_COUNT; i++)
    {
        auto& glow = _glows[i];
        if (glow.frame < sizeof(sGlowAlpha))
        {
            DrawCorners(graphicsContext, Point(_itemPosition.x + glow.offset.x, _itemPosition.y + glow.offset.y),
                width, height, z, _glowTexVramOffset, sGlowAlpha[glow.frame], GLOW_POLYGON_ID + i);
            glow.frame++;
        }
    }

    DrawCorners(graphicsContext, _selectorPosition, width, height, z, _texVramOffset, 31, POLYGON_ID);

    if (++_time >= _frameCount * FRAME_DURATION)
    {
        _time = 0;
    }
}

void CustomSelector::DrawCorners(GraphicsContext& graphicsContext, const Point& position, int width, int height, int z,
    u32 texVramOffset, u32 alpha, u32 polygonId) const
{
    const Rectangle bounds(position.x - OUTER_SIZE, position.y - OUTER_SIZE, width + 2 * OUTER_SIZE, height + 2 * OUTER_SIZE);
    if (!graphicsContext.IsVisible(bounds))
    {
        return;
    }

    Gx::MtxIdentity();
    Gx::Color(0x7FFF);
    Gx::PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGON_MODE_MODULATE, GX_DISPLAY_MODE_FRONT,
        false, false, false, GX_DEPTH_FUNC_LESS, false, alpha, polygonId);
    Gx::TexImageParam(texVramOffset >> 3, true, true, true, true, GX_TEXSIZE_32,
        GX_TEXSIZE_32, GX_TEXFMT_A5I3, false, GX_TEXGEN_NONE);
    Gx::TexPlttBase(_plttVramOffset >> 4);
    Gx::Begin(GX_PRIMITIVE_QUAD);
    for (int i = 0; i < 4; i++)
    {
        const bool right = i & 1;
        const bool bottom = i & 2;
        const int x = right ? bounds.GetRight() - CORNER_SIZE : bounds.GetLeft();
        const int y = bottom ? bounds.GetBottom() - CORNER_SIZE : bounds.GetTop();
        const auto addVertex = [=] (int dx, int dy)
        {
            // The texture repeats mirrored, which gives the opposite corner
            Gx::TexCoord(right ? dx + CORNER_SIZE : dx, bottom ? dy + CORNER_SIZE : dy);
            REG_GX_VTX_16 = GX_VTX_PACK((x + dx) << 6, (y + dy) << 3);
            REG_GX_VTX_16 = z << 6;
        };
        addVertex(0, 0);
        addVertex(0, CORNER_SIZE);
        addVertex(CORNER_SIZE, CORNER_SIZE);
        addVertex(CORNER_SIZE, 0);
    }
    Gx::End();
}

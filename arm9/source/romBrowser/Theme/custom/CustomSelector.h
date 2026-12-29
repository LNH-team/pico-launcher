#pragma once
#include <memory>
#include "core/math/Point.h"

class GraphicsContext;
class ITheme;
class View;
class VramContext;

/// @brief Animated selector of custom themes. Its top left corner is mirrored to the other corners.
class CustomSelector
{
public:
    /// @brief Loads the selector. Nothing is drawn when the theme has none.
    void LoadResources(const ITheme& theme, const VramContext& vramContext);

    /// @brief Draws the selector if the item has the focus.
    ///        Each item of a list must call this once per frame, the focused item last.
    void Draw(GraphicsContext& graphicsContext, const View& item, int width, int height, int z);

    /// @brief Copies the current animation frame to vram if it changed.
    void VBlank();

    /// @brief Must be called when an item is destroyed, as a new item can get the same address.
    void ForgetItem(const View& item);

private:
    struct Glow
    {
        /// @brief Relative to the selected item, so that the glow scrolls with the list.
        Point offset = Point(0, 0);
        /// @brief Number of frames since the glow appeared.
        u32 frame = UINT32_MAX;
    };

    /// @brief One glow is still fading out when the next one appears.
    static constexpr u32 GLOW_COUNT = 2;

    std::unique_ptr<u8[]> _frames;
    u32 _frameCount = 0;
    u32 _texVramOffset = 0;
    u32 _plttVramOffset = 0;
    u32 _time = 0;
    u32 _uploadedFrame = 0;

    bool _hasGlow = false;
    u32 _glowTexVramOffset = 0;
    Glow _glows[GLOW_COUNT];
    u32 _nextGlow = 0;

    /// @brief The item with the selector and its list. Only used for comparison, the list may no longer exist.
    const View* _item = nullptr;
    const View* _list = nullptr;
    Point _itemPosition = Point(0, 0);
    u32 _framesWithoutFocus = 0;

    /// @brief The selector stays in place while the list scrolls to the item.
    Point _selectorPosition = Point(0, 0);
    bool _isWaitingForScroll = false;
    u32 _framesWithoutScroll = 0;

    void TrackItem(const View& item);
    void MoveToItem(const View& item);
    void DrawCorners(GraphicsContext& graphicsContext, const Point& position, int width, int height, int z,
        u32 texVramOffset, u32 alpha, u32 polygonId) const;
};

#pragma once
#include "../../views/IconGridItemView.h"
#include "CustomSelector.h"

class CustomThemeInfo;

class CustomIconGridItemView : public IconGridItemView
{
    SHARED_ONLY(CustomIconGridItemView)

public:
    ~CustomIconGridItemView() override { _selector->ForgetItem(*this); }

    void Draw(GraphicsContext& graphicsContext) override;
    void VBlank() override;

    Rectangle GetBounds() const override
    {
        return Rectangle(_position.x + 2, _position.y + 2, 40, 40);
    }

private:
    const CustomThemeInfo* _customThemeInfo;
    u32 _texVramOffset;
    u32 _plttVramOffset;
    u32 _selectedTexVramOffset;
    u32 _selectedPlttVramOffset;
    CustomSelector* _selector;

    CustomIconGridItemView(std::unique_ptr<IRomBrowserItemViewModel> viewModel, const CustomThemeInfo* customThemeInfo,
        u32 texVramOffset, u32 plttVramOffset, u32 selectedTexVramOffset, u32 selectedPlttVramOffset,
        CustomSelector* selector)
        : IconGridItemView(std::move(viewModel)), _customThemeInfo(customThemeInfo), _texVramOffset(texVramOffset), _plttVramOffset(plttVramOffset)
        , _selectedTexVramOffset(selectedTexVramOffset), _selectedPlttVramOffset(selectedPlttVramOffset), _selector(selector) { }
};
/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <mooncake_ui/render/software_rasterizer.h>

namespace talk {

/**
 * @brief The normal renderer, with a short way for masks in one colour, also when they are scaled. The dots and the
 * icon are such masks, and most of the picture.
 */
class MaskRasterizer final : public mcui::render::IRasterizer {
public:
    void SetVectorScratch(mcui::render::VectorScratch scratch)
    {
        _normal.SetVectorScratch(scratch);
    }

    mcui::render::RenderStatus PrepareFrame(const mcui::render::DisplayList& list,
                                            const mcui::render::Rect& viewport) override
    {
        return _normal.PrepareFrame(list, viewport);
    }
    void FillRectRaw(const mcui::render::Surface& target, const mcui::render::Point& target_origin,
                     const mcui::render::Rect& clip_screen, mcui::render::Color color,
                     const mcui::render::IMaskSpanProvider* mask) override
    {
        _normal.FillRectRaw(target, target_origin, clip_screen, color, mask);
    }
    void Draw(const mcui::render::Surface& target, const mcui::render::Point& target_origin,
              const mcui::render::Rect& clip_screen, const mcui::render::DrawCmd& cmd,
              const mcui::render::IMaskSpanProvider* mask) override;
    // The same without a mask, for a part that is known to be inside the target and inside the command.
    void drawInside(const mcui::render::Surface& target, const mcui::render::Point& target_origin,
                    const mcui::render::Rect& part, const mcui::render::DrawCmd& cmd);

private:
    mcui::render::SoftwareRasterizer _normal;
};

}  // namespace talk

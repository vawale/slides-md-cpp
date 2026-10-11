#include "render/webgl2/point_cloud_view.hpp"

#include <emscripten/bind.h>

#include <span>
#include <string>

namespace
{

    using slides_md::render::webgl2::PointCloudView;
    using slides_md::render::webgl2::ViewOptions;

    // embind passes a Uint8Array as std::string (a copy in the WASM heap);
    // the view uploads it to the GPU and does not keep it.
    PointCloudView *
    create_view(const std::string &canvas_selector, const std::string &packed, const ViewOptions &options)
    {
        return new PointCloudView(canvas_selector, std::as_bytes(std::span{ packed }), options);
    }

} // namespace

EMSCRIPTEN_BINDINGS(slides_md_webgl2)
{
    emscripten::value_object<ViewOptions>("ViewOptions")
        .field("pointSize", &ViewOptions::point_size)
        .field("upIsNegativeY", &ViewOptions::up_is_negative_y)
        .field("autoRotate", &ViewOptions::auto_rotate)
        .field("background", &ViewOptions::background);

    // JS owns the view: call view.delete() to stop rendering and free it.
    emscripten::class_<PointCloudView>("PointCloudView")
        .constructor(&create_view, emscripten::allow_raw_pointers())
        .function("error", &PointCloudView::error);
}

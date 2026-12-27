#include "core/html_renderer.hpp"
#include "core/point_cloud.hpp"
#include "core/slide_splitter.hpp"

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <string>
#include <vector>

namespace
{

    std::vector<std::string> render_deck(const std::string &markdown)
    {
        return slides_md::render_deck(markdown);
    }

    std::vector<std::size_t> slide_start_lines(const std::string &markdown)
    {
        return slides_md::slide_start_lines(markdown);
    }

    // Parses, downsamples and packs a PLY file (passed as a Uint8Array).
    // Returns { data: Uint8Array } or { error: string }.
    emscripten::val pack_point_cloud(const std::string &ply_bytes, std::size_t max_points)
    {
        auto result = emscripten::val::object();
        const auto packed = slides_md::pack_ply(ply_bytes, max_points);
        if(!packed)
        {
            result.set("error", packed.error());
            return result;
        }
        // The memory view points into the WASM heap; slice() copies it out
        // before `packed` is destroyed.
        const auto view = emscripten::val{ emscripten::typed_memory_view(packed->size(), packed->data()) };
        result.set("data", view.call<emscripten::val>("slice"));
        return result;
    }

} // namespace

EMSCRIPTEN_BINDINGS(slides_md)
{
    emscripten::register_vector<std::string>("StringVector");
    emscripten::register_vector<std::size_t>("SizeVector");
    emscripten::function("renderDeck", &render_deck);
    emscripten::function("slideStartLines", &slide_start_lines);
    emscripten::function("packPointCloud", &pack_point_cloud);
    emscripten::constant("defaultMaxPoints", slides_md::default_max_points);
}

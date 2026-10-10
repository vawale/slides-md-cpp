#include "core/html_renderer.hpp"

#include <emscripten/bind.h>

#include <string>
#include <vector>

namespace
{

    std::vector<std::string> render_deck(const std::string &markdown)
    {
        return slides_md::render_deck(markdown);
    }

} // namespace

EMSCRIPTEN_BINDINGS(slides_md)
{
    emscripten::register_vector<std::string>("StringVector");
    emscripten::function("renderDeck", &render_deck);
}

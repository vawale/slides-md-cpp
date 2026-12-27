#include "cli/assets.hpp"
#include "cli/base64.hpp"
#include "cli/cli_options.hpp"
#include "cli/embed_assets.hpp"
#include "cli/presentation.hpp"
#include "core/block_parser.hpp"
#include "core/html_renderer.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

using slides_md::cli::parse_arguments;

namespace
{

    auto parse(std::initializer_list<std::string_view> args)
    {
        const std::vector<std::string_view> list{ args };
        return parse_arguments(list);
    }

} // namespace

TEST_CASE("base64 matches RFC 4648 test vectors")
{
    using slides_md::cli::base64_encode;
    CHECK(base64_encode("") == "");
    CHECK(base64_encode("f") == "Zg==");
    CHECK(base64_encode("fo") == "Zm8=");
    CHECK(base64_encode("foo") == "Zm9v");
    CHECK(base64_encode("foob") == "Zm9vYg==");
    CHECK(base64_encode("fooba") == "Zm9vYmE=");
    CHECK(base64_encode("foobar") == "Zm9vYmFy");
    CHECK(base64_encode(std::string_view{ "\xff\xfe\x00", 3 }) == "//4A");
}

TEST_CASE("arguments: defaults derived from the input")
{
    const auto options = parse({ "talks/intro.md" });
    REQUIRE(options);
    CHECK(options->input == "talks/intro.md");
    CHECK(options->output == "talks/intro.html");
    CHECK(options->title == "intro");
    CHECK_FALSE(options->embed_images);
}

TEST_CASE("arguments: explicit options")
{
    const auto options = parse({ "--embed-images", "-o", "out.html", "--title", "My Talk", "deck.md" });
    REQUIRE(options);
    CHECK(options->output == "out.html");
    CHECK(options->title == "My Talk");
    CHECK(options->embed_images);
    CHECK(parse({ "deck.md", "-o", "-" })->output == "-");
}

TEST_CASE("arguments: errors")
{
    CHECK(parse({}).error() == "missing input file");
    CHECK(parse({ "deck.md", "--bogus" }).error() == "unknown option '--bogus'");
    CHECK(parse({ "deck.md", "-o" }).error() == "option '-o' needs a value");
    CHECK(parse({ "a.md", "b.md" }).error() == "unexpected argument 'b.md'");
    CHECK(parse({ "--help" })->show_help);
    CHECK(parse({ "--version" })->show_version);
}

TEST_CASE("presentation page wraps slides and inlines assets")
{
    const std::vector<std::string> slides{ "<h1>One</h1>\n", "<p>Two</p>\n" };
    const auto html =
        slides_md::cli::build_presentation(slides, { .title = "A & B", .renderer = "threejs", .webgl2_module = {} });
    CHECK(html.starts_with("<!doctype html>"));
    CHECK(html.contains("<title>A &amp; B</title>"));
    CHECK(html.contains("<section class=\"slide\">\n<h1>One</h1>\n</section>"));
    CHECK(html.contains("<section class=\"slide\">\n<p>Two</p>\n</section>"));
    CHECK(html.contains("globalThis.slidesMd"));        // presenter.js inlined
    CHECK(html.contains(".slide.present"));             // theme.css inlined
    CHECK_FALSE(html.contains("src=\"presenter.js\"")); // nothing loaded from disk
    CHECK(html.contains("slidesMd.defaultRenderer = 'threejs';"));
    CHECK_FALSE(html.contains("slidesMd.loadWebgl2Module ="));
}

TEST_CASE("presentation inlines highlight.js only for decks with code")
{
    const auto build = [](const std::string &slide) {
        return slides_md::cli::build_presentation(
            std::vector{ slide }, { .title = "t", .renderer = "threejs", .webgl2_module = {} });
    };
    const auto code = build(slides_md::render_slide("```cmake\nproject(x)\n```\n"));
    CHECK(code.contains("Highlight.js v"));
    CHECK(code.contains("name:\"CMake\""));
    CHECK(code.contains(".hljs-keyword"));
    CHECK_FALSE(code.contains("cdnjs"));
    CHECK_FALSE(build(slides_md::render_slide("Only a `code span`\n")).contains("Highlight.js v"));
}

TEST_CASE("arguments: renderer")
{
    const auto renderers = slides_md::cli::available_renderers();
    CHECK(parse({ "deck.md" })->renderer == renderers.front());
    CHECK(parse({ "deck.md", "--renderer", "threejs" })->renderer == "threejs");
    CHECK(parse({ "deck.md", "-r", "vulkan" }).error().starts_with("unknown renderer 'vulkan'"));
    // webgl2 is preferred whenever the build has it.
    CHECK(slides_md::cli::webgl2_renderer_js().has_value() == (renderers.front() == "webgl2"));
}

TEST_CASE("presentation embeds the webgl2 module only when given")
{
    const std::vector<std::string> slides{ "<p>x</p>\n" };
    const auto html = slides_md::cli::build_presentation(
        slides, { .title = "t", .renderer = "webgl2", .webgl2_module = "export default 1;" });
    CHECK(html.contains("slidesMd.defaultRenderer = 'webgl2';"));
    CHECK(html.contains("import('data:text/javascript;base64,ZXhwb3J0IGRlZmF1bHQgMTs=')"));
}

TEST_CASE("uses_renderer looks at point cloud widgets")
{
    using slides_md::cli::uses_renderer;
    const std::vector<std::string> plain{ "<p>pointcloud</p>" };
    const std::vector<std::string> cloud{ R"(<div class="widget" data-kind="pointcloud" data-src="a"></div>)" };
    const std::vector<std::string> pinned{
        R"(<div class="widget" data-kind="pointcloud" data-renderer="threejs"></div>)",
    };
    CHECK_FALSE(uses_renderer(plain, "webgl2", "webgl2"));
    CHECK(uses_renderer(cloud, "webgl2", "webgl2"));
    CHECK_FALSE(uses_renderer(cloud, "webgl2", "threejs"));
    CHECK_FALSE(uses_renderer(pinned, "webgl2", "webgl2"));
    CHECK(uses_renderer(pinned, "threejs", "webgl2"));
}

TEST_CASE("embed_assets inlines local images and leaves remote URLs")
{
    const auto directory = std::filesystem::temp_directory_path() / "slides_md_test_images";
    std::filesystem::create_directories(directory / "img");
    std::ofstream{ directory / "img" / "dot.svg", std::ios::binary } << "<svg/>";

    auto document = slides_md::parse_document(
        "![a](img/dot.svg) ![b](https://example.com/x.png) ![c](missing.png) ![d](notes.txt)\n\n"
        "- **![e](img/dot.svg)**");
    std::vector<std::string> warnings;
    slides_md::cli::embed_assets(document, directory, { .images = true }, warnings);
    const auto html = slides_md::render_html(document);

    CHECK(html.contains("<img src=\"data:image/svg+xml;base64,PHN2Zy8+\" alt=\"a\">"));
    CHECK(html.contains("<img src=\"https://example.com/x.png\" alt=\"b\">"));
    CHECK(html.contains("<img src=\"missing.png\" alt=\"c\">"));
    CHECK(html.contains("<strong><img src=\"data:image/svg+xml;base64,PHN2Zy8+\" alt=\"e\"></strong>"));
    REQUIRE(warnings.size() == 2);
    CHECK(warnings[0].ends_with("missing.png: cannot read image, not embedded"));
    CHECK(warnings[1].ends_with("notes.txt: unknown image type, not embedded"));

    std::filesystem::remove_all(directory);
}

TEST_CASE("embed_assets always packs point clouds")
{
    const auto directory = std::filesystem::temp_directory_path() / "slides_md_test_clouds";
    std::filesystem::create_directories(directory);
    std::ofstream{ directory / "tri.ply", std::ios::binary } << "ply\nformat ascii 1.0\nelement vertex 3\n"
                                                                "property float x\nproperty float y\nproperty float z\n"
                                                                "end_header\n0 0 0\n1 0 0\n0 1 0\n";

    auto document = slides_md::parse_document(
        "```pointcloud src=\"tri.ply\" max-points=2\n```\n\n"
        "```pointcloud src=\"gone.ply\"\n```\n\n![img](x.png)");
    std::vector<std::string> warnings;
    slides_md::cli::embed_assets(document, directory, { .images = false }, warnings);
    const auto html = slides_md::render_html(document);

    // "SMPC" header + 2 points (max-points=2) => 40 + 12 bytes => base64 starts with "U01QQw".
    CHECK(html.contains("data-src=\"data:application/vnd.slides-md.pointcloud;base64,U01QQw"));
    CHECK(html.contains("data-src=\"gone.ply\""));
    CHECK(html.contains("<img src=\"x.png\"")); // images only with { .images = true }
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].ends_with("gone.ply: cannot read point cloud, not embedded"));

    std::filesystem::remove_all(directory);
}

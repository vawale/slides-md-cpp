#include "cli/base64.hpp"
#include "cli/cli_options.hpp"
#include "cli/embed_images.hpp"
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
    const auto html = slides_md::cli::build_presentation(slides, { .title = "A & B" });
    CHECK(html.starts_with("<!doctype html>"));
    CHECK(html.contains("<title>A &amp; B</title>"));
    CHECK(html.contains("<section class=\"slide\">\n<h1>One</h1>\n</section>"));
    CHECK(html.contains("<section class=\"slide\">\n<p>Two</p>\n</section>"));
    CHECK(html.contains("globalThis.slidesMd"));        // presenter.js inlined
    CHECK(html.contains(".slide.present"));             // theme.css inlined
    CHECK_FALSE(html.contains("src=\"presenter.js\"")); // nothing loaded from disk
}

TEST_CASE("embed_images inlines local files and leaves remote URLs")
{
    const auto directory = std::filesystem::temp_directory_path() / "slides_md_test_images";
    std::filesystem::create_directories(directory / "img");
    std::ofstream{ directory / "img" / "dot.svg", std::ios::binary } << "<svg/>";

    auto document = slides_md::parse_document(
        "![a](img/dot.svg) ![b](https://example.com/x.png) ![c](missing.png) ![d](notes.txt)\n\n"
        "- **![e](img/dot.svg)**");
    std::vector<std::string> warnings;
    slides_md::cli::embed_images(document, directory, warnings);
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

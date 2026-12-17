#include <texrender/render.h>

#include <charconv>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <string_view>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <csignal>
#endif

namespace {
using namespace texrender;
struct Arguments {
  Options options;
  Format format = Format::kSvg;
  std::optional<std::string_view> formula;
  std::optional<std::string_view> output;
};

bool Number(std::string_view value, int& n) {
  auto end = value.data() + value.size();
  auto result = std::from_chars(value.data(), end, n);
  return result.ec == std::errc{} && result.ptr == end;
}
std::optional<Color> Rgb(std::string_view value) {
  if (value.size() != 7 || value.front() != '#') return {};
  unsigned n;
  auto end = value.data() + value.size();
  auto result = std::from_chars(value.data() + 1, end, n, 16);
  if (result.ec != std::errc{} || result.ptr != end) return {};
  return Color{static_cast<std::uint8_t>(n >> 16),
               static_cast<std::uint8_t>(n >> 8), static_cast<std::uint8_t>(n)};
}
enum class Action { kRender, kHelp, kInvalid };

Action ParseOptions(const std::vector<std::string>& args, Arguments& a) {
  if (args.size() <= 1) return Action::kHelp;
  std::set<std::string_view> seen;
  bool positional = false;
  for (std::size_t i = 1; i < args.size(); ++i) {
    std::string_view key = args[i];
    if (positional || !key.starts_with("--")) {
      if (a.formula) return Action::kInvalid;
      a.formula = key;
      continue;
    }
    if (key == "--") {
      positional = true;
      continue;
    }
    if (key == "--help") return Action::kHelp;
    if (!seen.insert(key).second || ++i == args.size()) return Action::kInvalid;
    std::string_view value = args[i];
    if (key == "--format") {
      if (value == "svg")
        a.format = Format::kSvg;
      else if (value == "png")
        a.format = Format::kPng;
      else if (value == "jpeg")
        a.format = Format::kJpeg;
      else
        return Action::kInvalid;
    } else if (key == "--font-style") {
      if (value == "normal")
        a.options.font_style = FontStyle::kNormal;
      else if (value == "bold")
        a.options.font_style = FontStyle::kBold;
      else if (value == "italic")
        a.options.font_style = FontStyle::kItalic;
      else if (value == "bold-italic")
        a.options.font_style = FontStyle::kBoldItalic;
      else
        return Action::kInvalid;
    } else if (key == "--formula-style") {
      if (value == "line")
        a.options.formula_style = FormulaStyle::kLine;
      else if (value == "block")
        a.options.formula_style = FormulaStyle::kBlock;
      else
        return Action::kInvalid;
    } else if (key == "--size") {
      if (!Number(value, a.options.font_size)) return Action::kInvalid;
    } else if (key == "--padding") {
      if (!Number(value, a.options.padding)) return Action::kInvalid;
    } else if (key == "--color" || key == "--background") {
      if (key == "--background" && value == "transparent") continue;
      auto rgb = Rgb(value);
      if (!rgb) return Action::kInvalid;
      if (key == "--color")
        a.options.color = *rgb;
      else
        a.options.background = *rgb;
    } else if (key == "--output" && !value.empty()) {
      a.output = value;
    } else
      return Action::kInvalid;
  }
  return a.formula ? Action::kRender : Action::kInvalid;
}
bool Write(const Arguments& args, const Image& image) {
#ifndef _WIN32
  std::signal(SIGPIPE, SIG_IGN);
#endif
  if (args.output) {
    std::filesystem::path path(
        std::u8string(args.output->begin(), args.output->end()));
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(image.bytes.data()),
               image.bytes.size());
    file.close();
    return file.good();
  }
#ifdef _WIN32
  if (_setmode(_fileno(stdout), _O_BINARY) == -1) return false;
#endif
  return std::fwrite(image.bytes.data(), 1, image.bytes.size(), stdout) ==
             image.bytes.size() &&
         std::fflush(stdout) == 0 && !std::ferror(stdout);
}
}  // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
  std::vector<std::string> args;
  for (int i = 0; i < argc; ++i) {
    auto utf8 = std::filesystem::path(argv[i]).u8string();
    args.emplace_back(reinterpret_cast<const char*>(utf8.data()), utf8.size());
  }
#else
int main(int argc, char** argv) {
  std::vector<std::string> args(argv, argv + argc);
#endif
  Arguments a;
  const auto action = ParseOptions(args, a);
  if (action == Action::kHelp) {
    std::puts(R"(Usage: texrender [options] [--] formula

Render one TeX math expression without surrounding dollar signs.

  --format svg|png|jpeg     Output format (default: svg)
  --font-style STYLE        normal (default), bold, italic or bold-italic
  --formula-style STYLE     line (default) or block
  --size N                  Font size in pixels, 8-256 (default: 32)
  --padding N               Padding per side, 0-1024 pixels (default: 4)
  --color #RRGGBB           Formula color (default: #000000)
  --background COLOR        #RRGGBB or transparent (white for JPEG by default)
  --output PATH             Write to a file instead of standard output
  --help                    Show this help and exit
  --                        Treat the next argument as the formula

Example: texrender --output formula.svg "E=mc^2")");
    return 0;
  }
  if (action == Action::kInvalid) {
    std::fprintf(stderr, "Invalid arguments. Run texrender --help for usage.\n");
    return 2;
  }
  auto result = texrender::Render(*a.formula, a.format, a.options);
  if (auto* error = std::get_if<texrender::Error>(&result)) {
    std::fprintf(stderr, "%s", error->message.c_str());
    if (error->position) std::fprintf(stderr, " at byte %zu", *error->position);
    std::fputc('\n', stderr);
    return error->code == texrender::ErrorCode::kInvalidOption ? 2 : 3;
  }
  if (!Write(a, std::get<texrender::Image>(result))) {
    std::fprintf(stderr, "Cannot write image\n");
    return 4;
  }
  return 0;
}

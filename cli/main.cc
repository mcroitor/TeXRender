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
  std::optional<Format> format;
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
bool ParseOptions(const std::vector<std::string>& args, Arguments& a) {
  std::set<std::string_view> seen;
  bool positional = false;
  for (std::size_t i = 1; i < args.size(); ++i) {
    std::string_view key = args[i];
    if (positional || !key.starts_with("--")) {
      if (a.formula) return false;
      a.formula = key;
      continue;
    }
    if (key == "--") {
      positional = true;
      continue;
    }
    if (!seen.insert(key).second || ++i == args.size()) return false;
    std::string_view value = args[i];
    if (key == "--format") {
      if (value == "svg")
        a.format = Format::kSvg;
      else if (value == "png")
        a.format = Format::kPng;
      else if (value == "jpeg")
        a.format = Format::kJpeg;
      else
        return false;
    } else if (key == "--size") {
      if (!Number(value, a.options.font_size)) return false;
    } else if (key == "--padding") {
      if (!Number(value, a.options.padding)) return false;
    } else if (key == "--color" || key == "--background") {
      if (key == "--background" && value == "transparent") continue;
      auto rgb = Rgb(value);
      if (!rgb) return false;
      if (key == "--color")
        a.options.color = *rgb;
      else
        a.options.background = *rgb;
    } else if (key == "--output" && !value.empty()) {
      a.output = value;
    } else
      return false;
  }
  return a.format && a.formula;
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
  if (!ParseOptions(args, a)) {
    std::fprintf(stderr,
                 "Invalid arguments. Usage: texrender --format svg|png|jpeg "
                 "[options] formula\n");
    return 2;
  }
  auto result = texrender::Render(*a.formula, *a.format, a.options);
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

//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "predict_db.h"

using namespace rime;
using namespace rime::maoshan;

namespace {

int failures = 0;

void Check(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    ++failures;
  }
}

}  // namespace

int main() {
  path dir = std::filesystem::temp_directory_path() / "maoshan_predict_db_test";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  path db_path = dir / "test.assoc.txt";
  path user_path = dir / "test.assoc.txt.user";

  {
    std::ofstream out(db_path);
    out << "# association table\n";
    out << "你\t你好\t100\n";
    out << "你\t你们\t90\n";
    out << "好\t好的\t80\n";
  }

  {
    PredictDb db(db_path, user_path);
    Check(db.Load(), "load succeeds without a user file");
    const auto* candidates = db.Lookup("你");
    Check(candidates && candidates->size() == 2, "exact context lookup");
    Check(candidates && candidates->front().text == "你好",
          "candidates are sorted by weight");
    // Fallback: "迷你" is not a context, the last character is.
    candidates = db.Lookup("迷你");
    Check(candidates && candidates->front().text == "你好",
          "one-character suffix fallback");
    Check(db.Lookup("完全不存在") == nullptr, "unknown context returns null");

    db.Learn("你", "世界");
    db.Flush();
    candidates = db.Lookup("你");
    Check(candidates && candidates->front().text == "世界",
          "learned pair ranks first");
  }

  {
    PredictDb db(db_path, user_path);
    Check(db.Load(), "reload after learning");
    const auto* candidates = db.Lookup("你");
    Check(candidates && candidates->front().text == "世界",
          "learned pair persists");
  }

  std::filesystem::remove_all(dir);
  if (failures) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("all checks passed");
  return 0;
}

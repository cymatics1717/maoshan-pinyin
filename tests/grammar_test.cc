//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <cmath>

#include "grammar.h"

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

bool Near(double actual, double expected) {
  return std::fabs(actual - expected) < 1e-4;
}

}  // namespace

int main() {
  path dir = std::filesystem::temp_directory_path() / "maoshan_grammar_test";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  path table_path = dir / "test.lm.txt";

  {
    std::ofstream out(table_path);
    out << "# char bigram model\n";
    out << "U\t好\t-1.0\n";
    out << "U\t天\t-2.0\n";
    out << "B\t好\t-3.0\n";
    out << "B\t天\t-4.0\n";
    out << "G\t天气\t-0.5\n";
  }

  CharBigramModel model;
  Check(model.Load(table_path), "load succeeds");
  // 气 is unknown: seen pair 天气 comes from the table.
  Check(Near(model.LogProbability(0x5929, 0x6c14), -0.5), "stored bigram");
  // Unseen pair 好天: backoff of 好 plus unigram of 天.
  Check(Near(model.LogProbability(0x597d, 0x5929), -3.0 - 2.0),
        "backoff for unseen pair");
  // Unknown followers still get the unigram fallback of zero.
  Check(Near(model.LogProbability(0x597d, 0x4e0d), -3.0),
        "backoff without unigram");

  CharBigramModel missing;
  Check(!missing.Load(dir / "does-not-exist.txt"),
        "missing table is reported");
  Check(missing.empty(), "missing table stays empty");

  std::filesystem::remove_all(dir);
  if (failures) {
    std::fprintf(stderr, "%d failures\n", failures);
    return 1;
  }
  std::printf("all grammar tests passed\n");
  return 0;
}

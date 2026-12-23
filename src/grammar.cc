//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include "grammar.h"

#include <algorithm>
#include <fstream>

#include <rime/config.h>
#include <rime/deployer.h>
#include <rime/resource.h>
#include <rime/service.h>

namespace rime {
namespace maoshan {

namespace {

// Must match the penalty that Grammar::Evaluate applies when no grammar is
// configured (see rime/gear/grammar.h).
constexpr double kPenalty = -13.815510557964274;

uint32_t NextCodePoint(const string& text, size_t* pos) {
  const auto* bytes = reinterpret_cast<const unsigned char*>(text.data());
  size_t i = *pos;
  unsigned char lead = bytes[i];
  uint32_t code = lead;
  size_t length = 1;
  if (lead >= 0xf0) {
    code = lead & 0x07;
    length = 4;
  } else if (lead >= 0xe0) {
    code = lead & 0x0f;
    length = 3;
  } else if (lead >= 0xc0) {
    code = lead & 0x1f;
    length = 2;
  }
  for (size_t k = 1; k < length && i + k < text.size(); ++k) {
    code = (code << 6) | (bytes[i + k] & 0x3f);
  }
  *pos = i + length;
  return code;
}

uint32_t LastCodePoint(const string& text) {
  // UTF-8 continuation bytes are 0b10xxxxxx; walk back to the lead byte.
  size_t i = text.size();
  while (i > 0 && (static_cast<unsigned char>(text[i - 1]) & 0xc0) == 0x80) {
    --i;
  }
  if (i == 0) {
    return 0;
  }
  size_t pos = i - 1;
  return NextCodePoint(text, &pos);
}

uint64_t MakeKey(uint32_t c1, uint32_t c2) {
  return (static_cast<uint64_t>(c1) << 32) | c2;
}

size_t ParseChars(const string& field, uint32_t* chars, size_t max_chars) {
  size_t count = 0;
  size_t pos = 0;
  while (pos < field.size() && count < max_chars) {
    chars[count++] = NextCodePoint(field, &pos);
  }
  return count;
}

}  // namespace

bool CharBigramModel::Load(const path& file_path) {
  std::ifstream in(file_path.string());
  if (!in) {
    LOG(WARNING) << "missing language model table: " << file_path;
    return false;
  }
  unigram_.reserve(20000);
  backoff_.reserve(20000);
  string line;
  size_t line_number = 0;
  while (std::getline(in, line)) {
    ++line_number;
    if (line.empty() || line[0] == '#') {
      continue;
    }
    size_t first_tab = line.find('\t');
    size_t second_tab = line.find('\t', first_tab + 1);
    if (first_tab == string::npos || second_tab == string::npos) {
      continue;
    }
    const string kind = line.substr(0, first_tab);
    const string key = line.substr(first_tab + 1, second_tab - first_tab - 1);
    const float value = std::stof(line.substr(second_tab + 1));
    uint32_t chars[2];
    if (kind == "U" && ParseChars(key, chars, 1) == 1) {
      unigram_[chars[0]] = value;
    } else if (kind == "B" && ParseChars(key, chars, 1) == 1) {
      backoff_[chars[0]] = value;
    } else if (kind == "G" && ParseChars(key, chars, 2) == 2) {
      bigrams_.push_back({MakeKey(chars[0], chars[1]), value});
    }
  }
  std::sort(bigrams_.begin(), bigrams_.end(),
            [](const BigramEntry& a, const BigramEntry& b) {
              return a.key < b.key;
            });
  LOG(INFO) << "loaded language model: " << unigram_.size() << " chars, "
            << bigrams_.size() << " bigrams from " << file_path;
  return true;
}

double CharBigramModel::LogProbability(uint32_t c1, uint32_t c2) const {
  const uint64_t key = MakeKey(c1, c2);
  auto it = std::lower_bound(
      bigrams_.begin(), bigrams_.end(), key,
      [](const BigramEntry& entry, uint64_t k) { return entry.key < k; });
  if (it != bigrams_.end() && it->key == key) {
    return it->log_prob;
  }
  double score = 0.0;
  auto backoff = backoff_.find(c1);
  if (backoff != backoff_.end()) {
    score += backoff->second;
  }
  auto unigram = unigram_.find(c2);
  if (unigram != unigram_.end()) {
    score += unigram->second;
  }
  return score;
}

MaoshanGrammar::MaoshanGrammar(Config* config) {
  string table = "maoshan_pinyin.lm.txt";
  if (config) {
    config->GetString("grammar/lm_table", &table);
    config->GetDouble("grammar/scale", &scale_);
  }
  the<ResourceResolver> resolver(
      Service::instance().CreateResourceResolver({"grammar_lm", "", ""}));
  model_.Load(resolver->ResolvePath(table));
}

double MaoshanGrammar::Query(const string& context,
                             const string& word,
                             bool /*is_rear*/) {
  const uint32_t previous = context.empty() ? 0 : LastCodePoint(context);
  return kPenalty + scale_ * ScoreWord(previous, word);
}

double MaoshanGrammar::ScoreWord(uint32_t previous_char,
                                 const string& word) const {
  double score = 0.0;
  size_t pos = 0;
  while (pos < word.size()) {
    const uint32_t current = NextCodePoint(word, &pos);
    if (previous_char) {
      score += model_.LogProbability(previous_char, current);
    }
    previous_char = current;
  }
  return score;
}

Grammar* MaoshanGrammarComponent::Create(Config* config) {
  string table;
  if (!config || !config->GetString("grammar/lm_table", &table)) {
    // Not enabled for this schema; keep the default sentence-making strategy.
    return nullptr;
  }
  auto* grammar = new MaoshanGrammar(config);
  if (grammar->empty()) {
    delete grammar;
    return nullptr;
  }
  return grammar;
}

}  // namespace maoshan
}  // namespace rime

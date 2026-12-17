//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include "predict_db.h"

#include <algorithm>
#include <filesystem>

namespace rime {
namespace maoshan {

namespace {
const double kUserPairWeight = 1000.0;

bool SplitLine(const string& line, vector<string>* fields) {
  fields->clear();
  size_t start = 0;
  while (true) {
    size_t tab = line.find('\t', start);
    if (tab == string::npos) {
      fields->push_back(line.substr(start));
      break;
    }
    fields->push_back(line.substr(start, tab - start));
    start = tab + 1;
  }
  return !fields->empty();
}
}  // namespace

PredictDb::PredictDb(const path& db_path,
                     const path& user_path,
                     size_t max_entries_per_context)
    : db_path_(db_path),
      user_path_(user_path),
      max_entries_per_context_(max_entries_per_context) {}

PredictDb::~PredictDb() {
  Flush();
}

bool PredictDb::Load() {
  EntryMap entries;
  LoadFile(db_path_, &entries, /*has_weight=*/true, 1.0);
  LoadFile(user_path_, &entries, /*has_weight=*/false, kUserPairWeight);
  Rebuild(std::move(entries));
  return true;
}

bool PredictDb::LoadFile(const path& file_path,
                         EntryMap* entries,
                         bool has_weight,
                         double default_weight) {
  std::ifstream in(file_path);
  if (!in.is_open()) {
    return false;
  }
  string line;
  vector<string> fields;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') {
      continue;
    }
    if (!SplitLine(line, &fields) || fields.size() < 2) {
      continue;
    }
    const string& context = fields[0];
    const string& word = fields[1];
    if (context.empty() || word.empty()) {
      continue;
    }
    double weight = default_weight;
    if (has_weight && fields.size() >= 3) {
      try {
        weight = std::stod(fields[2]);
      } catch (...) {
        weight = 1.0;
      }
    }
    (*entries)[context][word] += weight;
  }
  return true;
}

void PredictDb::Rebuild(EntryMap&& entries) {
  entries_.clear();
  for (auto& context : entries) {
    vector<AssocEntry> candidates;
    candidates.reserve(context.second.size());
    for (auto& word : context.second) {
      candidates.push_back({word.first, word.second});
    }
    std::sort(candidates.begin(), candidates.end(),
              [](const AssocEntry& a, const AssocEntry& b) {
                return a.weight > b.weight;
              });
    if (candidates.size() > max_entries_per_context_) {
      candidates.resize(max_entries_per_context_);
    }
    if (!candidates.empty()) {
      entries_[context.first] = std::move(candidates);
    }
  }
}

string PredictDb::LongestSuffix(const string& text, size_t num_chars) {
  size_t pos = text.size();
  for (size_t i = 0; i < num_chars && pos > 0; ++i) {
    do {
      --pos;
    } while (pos > 0 && (static_cast<unsigned char>(text[pos]) & 0xC0) == 0x80);
  }
  return text.substr(pos);
}

const vector<AssocEntry>* PredictDb::Lookup(const string& context) const {
  if (context.empty()) {
    return nullptr;
  }
  auto it = entries_.find(context);
  if (it != entries_.end()) {
    return &it->second;
  }
  for (size_t n = 2; n >= 1; --n) {
    string suffix = LongestSuffix(context, n);
    if (suffix == context) {
      continue;
    }
    it = entries_.find(suffix);
    if (it != entries_.end()) {
      return &it->second;
    }
  }
  return nullptr;
}

void PredictDb::Learn(const string& context, const string& word) {
  if (context.empty() || word.empty()) {
    return;
  }
  auto& candidates = entries_[context];
  auto found = std::find_if(
      candidates.begin(), candidates.end(),
      [&word](const AssocEntry& entry) { return entry.text == word; });
  if (found != candidates.end()) {
    found->weight += kUserPairWeight;
  } else {
    candidates.push_back({word, kUserPairWeight});
  }
  std::sort(candidates.begin(), candidates.end(),
            [](const AssocEntry& a, const AssocEntry& b) {
              return a.weight > b.weight;
            });
  if (candidates.size() > max_entries_per_context_) {
    candidates.resize(max_entries_per_context_);
  }

  if (!user_out_.is_open()) {
    std::error_code ec;
    std::filesystem::create_directories(user_path_.parent_path(), ec);
    user_out_.open(user_path_, std::ios::app);
  }
  if (user_out_.is_open()) {
    user_out_ << context << '\t' << word << '\n';
    user_out_.flush();
  }
}

void PredictDb::Flush() {
  if (user_out_.is_open()) {
    user_out_.flush();
    user_out_.close();
  }
}

}  // namespace maoshan
}  // namespace rime

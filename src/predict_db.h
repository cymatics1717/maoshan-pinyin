//
// Copyright RIME Developers
// Distributed under the BSD License
//
// Next-word association database for the Maoshan Pinyin input method.
//
#ifndef RIME_MAOSHAN_PINYIN_PREDICT_DB_H_
#define RIME_MAOSHAN_PINYIN_PREDICT_DB_H_

#include <fstream>

#include <rime/common.h>

namespace rime {
namespace maoshan {

struct AssocEntry {
  string text;
  double weight = 0.0;
};

// Loads a plain-text association table and learns new word pairs.
//
// Table format (UTF-8, tab separated):
//
//   context<TAB>word<TAB>weight
//
// Lines starting with '#' are ignored. The table can be generated from any
// Sogou cell dictionary with tools/sogou_dict.py.
class PredictDb {
 public:
  PredictDb(const path& db_path,
            const path& user_path,
            size_t max_entries_per_context = 64);
  ~PredictDb();

  // Returns false only when the database cannot be used at all. Missing
  // files are fine: the database starts empty and learns from user input.
  bool Load();

  // Finds the best association list for the given context. Falls back to
  // shorter UTF-8 suffixes (last two characters, then last character).
  const vector<AssocEntry>* Lookup(const string& context) const;

  // Records that `word` was typed right after `context`.
  void Learn(const string& context, const string& word);

  void Flush();

 private:
  using EntryMap = map<string, map<string, double>>;

  bool LoadFile(const path& file_path,
                EntryMap* entries,
                bool has_weight,
                double default_weight);
  void Rebuild(EntryMap&& entries);
  static string LongestSuffix(const string& text, size_t num_chars);

  path db_path_;
  path user_path_;
  size_t max_entries_per_context_;
  map<string, vector<AssocEntry>> entries_;
  std::ofstream user_out_;
};

}  // namespace maoshan
}  // namespace rime

#endif  // RIME_MAOSHAN_PINYIN_PREDICT_DB_H_

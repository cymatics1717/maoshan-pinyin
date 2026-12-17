//
// Copyright RIME Developers
// Distributed under the BSD License
//
#ifndef RIME_MAOSHAN_PINYIN_PREDICT_ENGINE_H_
#define RIME_MAOSHAN_PINYIN_PREDICT_ENGINE_H_

#include <rime/component.h>

#include "predict_db.h"

namespace rime {

class Config;
class Context;
struct Segment;
struct Ticket;

namespace maoshan {

// Shared per-schema association engine. Both the predictor processor and the
// predict translator talk to the same instance so that a lookup is done once.
class PredictEngine : public Class<PredictEngine, const Ticket&> {
 public:
  PredictEngine(an<PredictDb> db, int max_candidates, int max_iterations);
  ~PredictEngine();

  bool Predict(Context* ctx, const string& context_query);
  void Learn(const string& context, const string& word);
  void Clear();
  void CreatePredictSegment(Context* ctx) const;

  const vector<AssocEntry>* candidates() const { return candidates_; }
  const string& query() const { return query_; }
  int max_candidates() const { return max_candidates_; }
  int max_iterations() const { return max_iterations_; }

 private:
  an<PredictDb> db_;
  int max_candidates_;
  int max_iterations_;
  string query_;
  const vector<AssocEntry>* candidates_ = nullptr;
};

class PredictEngineComponent : public PredictEngine::Component {
 public:
  PredictEngineComponent();
  ~PredictEngineComponent() override;

  PredictEngine* Create(const Ticket& ticket) override;
  an<PredictEngine> GetInstance(const Ticket& ticket);

 private:
  map<string, weak<PredictEngine>> instances_;
};

}  // namespace maoshan
}  // namespace rime

#endif  // RIME_MAOSHAN_PINYIN_PREDICT_ENGINE_H_

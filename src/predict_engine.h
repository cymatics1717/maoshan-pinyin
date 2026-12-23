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

// Shared per-schema association database. The engine keeps no per-session
// state: the predictor and the predict translator both look candidates up
// from the context that owns the prediction segment, so suggestions are never
// shared between windows.
class PredictEngine : public Class<PredictEngine, const Ticket&> {
 public:
  PredictEngine(an<PredictDb> db, int max_candidates, int max_iterations);
  ~PredictEngine();

  const vector<AssocEntry>* Lookup(const string& context) const;
  void Learn(const string& context, const string& word);
  void CreatePredictSegment(Context* ctx) const;

  int max_candidates() const { return max_candidates_; }
  int max_iterations() const { return max_iterations_; }

 private:
  an<PredictDb> db_;
  int max_candidates_;
  int max_iterations_;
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

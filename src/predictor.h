//
// Copyright RIME Developers
// Distributed under the BSD License
//
#ifndef RIME_MAOSHAN_PINYIN_PREDICTOR_H_
#define RIME_MAOSHAN_PINYIN_PREDICTOR_H_

#include <rime/processor.h>

#include "predict_engine.h"

namespace rime {

class Context;

namespace maoshan {

// Turns the last committed text into a "prediction" segment, so that the
// predict translator can offer next-word candidates without any input.
class Predictor : public Processor {
 public:
  Predictor(const Ticket& ticket, an<PredictEngine> engine);
  ~Predictor() override;

  ProcessResult ProcessKeyEvent(const KeyEvent& key_event) override;

 protected:
  void OnSelect(Context* ctx);
  void OnContextUpdate(Context* ctx);
  void OnAbort(Context* ctx);
  void PredictAndUpdate(Context* ctx, const string& context_query);

 private:
  enum Action { kUnspecified, kSelect, kDelete };

  Action last_action_ = kUnspecified;
  bool self_updating_ = false;
  int iteration_counter_ = 0;
  an<PredictEngine> predict_engine_;
  connection select_connection_;
  connection update_connection_;
  connection abort_connection_;
  string last_commit_text_;
  string previous_commit_text_;
};

class PredictorComponent : public Predictor::Component {
 public:
  explicit PredictorComponent(an<PredictEngineComponent> engine_factory);
  ~PredictorComponent() override;

  Predictor* Create(const Ticket& ticket) override;

 private:
  an<PredictEngineComponent> engine_factory_;
};

}  // namespace maoshan
}  // namespace rime

#endif  // RIME_MAOSHAN_PINYIN_PREDICTOR_H_

//
// Copyright RIME Developers
// Distributed under the BSD License
//
#ifndef RIME_MAOSHAN_PINYIN_PREDICT_TRANSLATOR_H_
#define RIME_MAOSHAN_PINYIN_PREDICT_TRANSLATOR_H_

#include <rime/translator.h>

#include "predict_engine.h"

namespace rime {

struct Segment;

namespace maoshan {

class PredictTranslator : public Translator {
 public:
  PredictTranslator(const Ticket& ticket, an<PredictEngine> engine);

  an<Translation> Query(const string& input, const Segment& segment) override;

 private:
  an<PredictEngine> predict_engine_;
};

class PredictTranslatorComponent : public PredictTranslator::Component {
 public:
  explicit PredictTranslatorComponent(
      an<PredictEngineComponent> engine_factory);
  ~PredictTranslatorComponent() override;

  PredictTranslator* Create(const Ticket& ticket) override;

 private:
  an<PredictEngineComponent> engine_factory_;
};

}  // namespace maoshan
}  // namespace rime

#endif  // RIME_MAOSHAN_PINYIN_PREDICT_TRANSLATOR_H_

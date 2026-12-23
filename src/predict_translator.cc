//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include "predict_translator.h"

#include <rime/candidate.h>
#include <rime/context.h>
#include <rime/engine.h>
#include <rime/segmentation.h>
#include <rime/translation.h>

namespace rime {
namespace maoshan {

PredictTranslator::PredictTranslator(const Ticket& ticket,
                                     an<PredictEngine> engine)
    : Translator(ticket), predict_engine_(std::move(engine)) {}

an<Translation> PredictTranslator::Query(const string& /*input*/,
                                         const Segment& segment) {
  if (!predict_engine_ || !segment.HasTag("prediction")) {
    return nullptr;
  }
  // Read the query from this session's own commit history. The engine is
  // shared between windows, so it must not cache the last lookup.
  Context* ctx = engine_ ? engine_->context() : nullptr;
  if (!ctx || ctx->commit_history().empty()) {
    return nullptr;
  }
  const vector<AssocEntry>* candidates =
      predict_engine_->Lookup(ctx->commit_history().back().text);
  if (!candidates || candidates->empty()) {
    return nullptr;
  }
  auto translation = New<FifoTranslation>();
  size_t end = segment.end;
  int max_candidates = predict_engine_->max_candidates();
  int count = 0;
  for (const auto& candidate : *candidates) {
    translation->Append(
        New<SimpleCandidate>("prediction", end, end, candidate.text));
    if (max_candidates > 0 && ++count >= max_candidates) {
      break;
    }
  }
  return translation;
}

PredictTranslatorComponent::PredictTranslatorComponent(
    an<PredictEngineComponent> engine_factory)
    : engine_factory_(std::move(engine_factory)) {}

PredictTranslatorComponent::~PredictTranslatorComponent() = default;

PredictTranslator* PredictTranslatorComponent::Create(const Ticket& ticket) {
  return new PredictTranslator(ticket, engine_factory_->GetInstance(ticket));
}

}  // namespace maoshan
}  // namespace rime

//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include <rime/component.h>
#include <rime/registry.h>
#include <rime_api.h>

#include "grammar.h"
#include "maoshan_editor.h"
#include "predict_engine.h"
#include "predict_translator.h"
#include "predictor.h"

using namespace rime;
using namespace rime::maoshan;

static void rime_maoshan_pinyin_initialize() {
  Registry& r = Registry::instance();
  an<PredictEngineComponent> engine_factory = New<PredictEngineComponent>();
  r.Register("maoshan_predictor", new PredictorComponent(engine_factory));
  r.Register("maoshan_editor", new MaoshanEditorComponent());
  r.Register("maoshan_predict_translator",
             new PredictTranslatorComponent(engine_factory));
  r.Register("grammar", new MaoshanGrammarComponent());
}

static void rime_maoshan_pinyin_finalize() {}

RIME_REGISTER_MODULE(maoshan_pinyin)

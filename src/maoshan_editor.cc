//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include "maoshan_editor.h"

#include <rime/composition.h>
#include <rime/context.h>
#include <rime/engine.h>
#include <rime/key_event.h>
#include <rime/key_table.h>

namespace rime {
namespace maoshan {

MaoshanEditor::MaoshanEditor(const Ticket& ticket) : Processor(ticket) {}

ProcessResult MaoshanEditor::ProcessKeyEvent(const KeyEvent& key_event) {
  if (key_event.release() || key_event.ctrl() || key_event.alt() ||
      key_event.super()) {
    return kNoop;
  }
  if (key_event.keycode() != XK_Escape) {
    // Everything else (including Enter) falls through to the standard
    // processors: express_editor commits the raw input on the first Enter,
    // like Microsoft Pinyin.
    return kNoop;
  }
  Context* ctx = engine_->context();
  // Microsoft Pinyin deletes the whole composition on Esc.
  if (!ctx->IsComposing()) {
    return kNoop;
  }
  ctx->Clear();
  return kAccepted;
}

MaoshanEditor* MaoshanEditorComponent::Create(const Ticket& ticket) {
  return new MaoshanEditor(ticket);
}

}  // namespace maoshan
}  // namespace rime

//
// Copyright RIME Developers
// Distributed under the BSD License
//
#ifndef RIME_MAOSHAN_PINYIN_MAOSHAN_EDITOR_H_
#define RIME_MAOSHAN_PINYIN_MAOSHAN_EDITOR_H_

#include <rime/processor.h>

namespace rime {
namespace maoshan {

// Microsoft Pinyin style Esc: Esc deletes the whole composition.
class MaoshanEditor : public Processor {
 public:
  explicit MaoshanEditor(const Ticket& ticket);

  ProcessResult ProcessKeyEvent(const KeyEvent& key_event) override;
};

class MaoshanEditorComponent : public MaoshanEditor::Component {
 public:
  MaoshanEditorComponent() = default;

  MaoshanEditor* Create(const Ticket& ticket) override;
};

}  // namespace maoshan
}  // namespace rime

#endif  // RIME_MAOSHAN_PINYIN_MAOSHAN_EDITOR_H_

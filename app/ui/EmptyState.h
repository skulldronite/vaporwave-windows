#pragma once
#include "ui/Widget.h"

namespace cr {

// Switch a page section without leaving keyboard focus in content that is now hidden.
void SetPageSectionVisible(Widget& section, bool visible);

class EmptyState : public Widget {
public:
    EmptyState(const wchar_t* glyph, const std::wstring& title, const std::wstring& message,
               const std::vector<std::shared_ptr<Widget>>& actions = {});
    void setContent(const wchar_t* glyph, const std::wstring& title, const std::wstring& message);
    void setActionsVisible(bool showActions);
    void arrange(Rect r) override;

private:
    std::shared_ptr<Stack> m_column, m_actions;
    std::shared_ptr<Label> m_glyph, m_title, m_message;
};

}  // namespace cr

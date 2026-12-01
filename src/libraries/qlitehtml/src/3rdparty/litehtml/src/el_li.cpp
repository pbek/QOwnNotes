#include "el_li.h"

#include <climits>

#include "document.h"
#include "html.h"

litehtml::el_li::el_li(const std::shared_ptr<litehtml::document>& doc) : litehtml::html_tag(doc) {}

int litehtml::el_li::render(int x, int y, int max_width, bool second_pass) {
  if (m_list_style_type >= list_style_type_armenian && !m_index_initialized) {
    if (auto p = parent()) {
      const auto hasStart = p->get_attr(_t("start"));
      int index = hasStart ? t_atoi(hasStart) : 1;
      for (int i = 0, n = (int)p->get_children_count(); i < n; ++i) {
        auto child = p->get_child(i);
        if (child.get() == this) {
          m_list_index = index;
          break;
        }
        if (index < INT_MAX && !t_strcmp(child->get_tagName(), _t("li"))) {
          ++index;
        }
      }
    }

    m_index_initialized = true;
  }

  return html_tag::render(x, y, max_width, second_pass);
}

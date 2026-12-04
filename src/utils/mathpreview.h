#ifndef MATHPREVIEW_H
#define MATHPREVIEW_H

#include <QString>

class QColor;

namespace Utils::MathPreview {

inline constexpr auto settingKey = "MainWindow/noteTextView.renderLatexMath";
inline constexpr bool enabledByDefault = true;

// Typeset the equation elements left by MD4C and any preview scripts on the GUI thread.
QString render(const QString &html, const QColor &color, int fontPixelSize);

}    // namespace Utils::MathPreview

#endif

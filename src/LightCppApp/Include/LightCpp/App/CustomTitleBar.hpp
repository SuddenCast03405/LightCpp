// CustomTitleBar — optional frameless self-drawn title bar (UI-06).
// Native OS window decorations remain the default unless explicitly opted in.

#pragma once

#include <QList>
#include <QPoint>
#include <QWidget>

class QHBoxLayout;
class QLabel;
class QToolButton;

namespace LightCpp::App {

class CustomTitleBar : public QWidget {
    Q_OBJECT
public:
    explicit CustomTitleBar(QWidget* parent = nullptr);
    ~CustomTitleBar() override = default;

    void setTitleText(const QString& title, const QString& subtitle = {});
    [[nodiscard]] QString titleText() const;
    [[nodiscard]] QString subtitleText() const;

    /// Mount an optional plugin accessory widget (replaces any prior one).
    void setAccessoryWidget(QWidget* widget);
    /// Append a widget from IdeUiExtension::Area::TitleBar.
    void addExtensionWidget(QWidget* widget);
    void clearExtensionWidgets();

signals:
    void minimizeRequested();
    void maximizeRestoreRequested();
    void closeRequested();

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    QLabel* titleLabel_ = nullptr;
    QLabel* subtitleLabel_ = nullptr;
    QHBoxLayout* accessoryLayout_ = nullptr;
    QWidget* accessoryWidget_ = nullptr;
    QHBoxLayout* extensionLayout_ = nullptr;
    QList<QWidget*> extensionWidgets_;
    QToolButton* minButton_ = nullptr;
    QToolButton* maxButton_ = nullptr;
    QToolButton* closeButton_ = nullptr;
    bool dragging_ = false;
    QPoint dragOffset_;
};

}  // namespace LightCpp::App

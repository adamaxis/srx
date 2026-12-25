#pragma once

#include "field_scene_runtime.hpp"

#include <QKeySequence>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QShortcut>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>

namespace shadowrun::ghidra_conversion::qt_runtime {

inline void install_debug_lua_console_overlay(
    QWidget* host, FieldSceneRuntime& runtime,
    std::function<void()> pause_input) {
    auto* panel = new QWidget(host);
    panel->setGeometry(24, 24, host->width() - 48, 240);
    auto* layout = new QVBoxLayout(panel);
    auto* scrollback = new QPlainTextEdit(panel);
    scrollback->setReadOnly(true);
    auto* input = new QLineEdit(panel);
    layout->addWidget(scrollback);
    layout->addWidget(input);
    panel->hide();

    auto* toggle = new QShortcut(QKeySequence(QStringLiteral("~")), host);
    toggle->setContext(Qt::WidgetWithChildrenShortcut);
    QObject::connect(toggle, &QShortcut::activated, panel, [=] {
        const bool opening = !panel->isVisible();
        panel->setVisible(opening);
        if (opening) {
            pause_input();
            panel->raise();
            input->setFocus();
        } else {
            host->setFocus();
        }
    });
    QObject::connect(input, &QLineEdit::returnPressed, panel, [=, &runtime] {
        const auto line = input->text();
        input->clear();
        scrollback->appendPlainText(QStringLiteral("> ") + line);
        const auto result = runtime.execute_console_lua(line.toStdString());
        if (!result.empty()) {
            scrollback->appendPlainText(QString::fromStdString(result));
        }
    });
}

}

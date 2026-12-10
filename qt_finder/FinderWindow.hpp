#pragma once

#include <QMainWindow>
#include <QStringList>
#include "VirtualFS.hpp"

class QListWidget;
class QListWidgetItem;
class QTreeWidget;
class QTreeWidgetItem;
class QPlainTextEdit;
class QLineEdit;
class QLabel;
class QToolButton;

class FinderWindow : public QMainWindow{
public:
    explicit FinderWindow(QWidget* parent = nullptr);

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    VirtualFS fs;
    QStringList history;
    int history_pos = 0;

    QTreeWidget* sidebar = nullptr;
    QListWidget* view = nullptr;
    QPlainTextEdit* preview = nullptr;
    QPlainTextEdit* console = nullptr;
    QLineEdit* command = nullptr;
    QLabel* path_label = nullptr;
    QLabel* prompt = nullptr;
    QLabel* status = nullptr;
    QToolButton* up_button = nullptr;

    void build_ui();
    void refresh();
    void fill_sidebar(QTreeWidgetItem* parent, const std::string& path);

    void execute(const QString& line);
    void run_command(const QString& cmd, const QStringList& args);
    void print(const QString& text);
    void print_error(const QString& text);

    void open_item(QListWidgetItem* item);
    void show_file(const std::string& path);
    void complete();
    QString child_path(const QString& name) const;
};

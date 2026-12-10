#include "FinderWindow.hpp"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProcess>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

namespace{

const int IS_DIR_ROLE = Qt::UserRole;
const int PATH_ROLE = Qt::UserRole + 1;

const QStringList COMMANDS = {"ls", "mkdir", "touch", "cat", "cd", "pwd", "rm", "mv", "clear", "help"};

QString quote(const QString& text){
    return "\"" + text + "\"";
}

QString to_qt(const std::string& text){
    return QString::fromStdString(text);
}

}

FinderWindow::FinderWindow(QWidget* parent) : QMainWindow(parent){
    setAcceptDrops(true);
    build_ui();
    refresh();
    print("VirtualFS Finder. Введите help, чтобы увидеть список команд.");
    print("Реальные файлы можно перетащить в окно — они прикрепятся к текущей директории.");
    command->setFocus();
}

void FinderWindow::build_ui(){
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    QFileIconProvider icons;

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(6);

    auto* home_button = new QToolButton;
    home_button->setIcon(style()->standardIcon(QStyle::SP_DirHomeIcon));
    home_button->setToolTip("cd /");
    connect(home_button, &QToolButton::clicked, this, [this]{ execute("cd /"); });

    up_button = new QToolButton;
    up_button->setIcon(style()->standardIcon(QStyle::SP_FileDialogToParent));
    up_button->setToolTip("cd ..");
    connect(up_button, &QToolButton::clicked, this, [this]{ execute("cd .."); });

    path_label = new QLabel;
    QFont path_font = path_label->font();
    path_font.setBold(true);
    path_font.setPointSize(path_font.pointSize() + 2);
    path_label->setFont(path_font);

    auto* view_button = new QToolButton;
    view_button->setText("Список");
    view_button->setCheckable(true);
    connect(view_button, &QToolButton::toggled, this, [this](bool as_list){
        view->setViewMode(as_list ? QListView::ListMode : QListView::IconMode);
        view->setIconSize(as_list ? QSize(20, 20) : QSize(48, 48));
        view->setGridSize(as_list ? QSize() : QSize(110, 86));
    });

    auto* top = new QHBoxLayout;
    top->addWidget(home_button);
    top->addWidget(up_button);
    top->addSpacing(6);
    top->addWidget(path_label, 1);
    top->addWidget(view_button);

    sidebar = new QTreeWidget;
    sidebar->setHeaderHidden(true);
    sidebar->setMinimumWidth(170);
    connect(sidebar, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int){
        execute("cd " + quote(item->data(0, PATH_ROLE).toString()));
    });

    view = new QListWidget;
    view->setViewMode(QListView::IconMode);
    view->setIconSize(QSize(48, 48));
    view->setGridSize(QSize(110, 86));
    view->setResizeMode(QListView::Adjust);
    view->setMovement(QListView::Static);
    view->setWordWrap(true);
    view->setSpacing(4);
    view->installEventFilter(this);
    connect(view, &QListWidget::itemDoubleClicked, this, &FinderWindow::open_item);
    connect(view, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* current, QListWidgetItem*){
        if(current != nullptr && !current->data(IS_DIR_ROLE).toBool()){
            show_file(current->data(PATH_ROLE).toString().toStdString());
        }
    });

    preview = new QPlainTextEdit;
    preview->setReadOnly(true);
    preview->setFont(mono);
    preview->setPlaceholderText("Выберите файл, чтобы увидеть его содержимое");

    auto* panes = new QSplitter(Qt::Horizontal);
    panes->addWidget(sidebar);
    panes->addWidget(view);
    panes->addWidget(preview);
    panes->setStretchFactor(1, 1);
    panes->setSizes({200, 600, 320});

    console = new QPlainTextEdit;
    console->setReadOnly(true);
    console->setFont(mono);
    console->setMaximumBlockCount(5000);

    prompt = new QLabel;
    prompt->setFont(mono);

    command = new QLineEdit;
    command->setFont(mono);
    command->setPlaceholderText("ls, mkdir, touch, cat, cd, rm, mv, pwd, help");
    command->installEventFilter(this);
    connect(command, &QLineEdit::returnPressed, this, [this]{
        QString line = command->text().trimmed();
        command->clear();
        if(line.isEmpty()){
            return;
        }
        if(history.isEmpty() || history.last() != line){
            history.append(line);
        }
        history_pos = static_cast<int>(history.size());
        execute(line);
    });

    auto* input_row = new QHBoxLayout;
    input_row->addWidget(prompt);
    input_row->addWidget(command, 1);

    auto* bottom = new QWidget;
    auto* bottom_layout = new QVBoxLayout(bottom);
    bottom_layout->setContentsMargins(0, 0, 0, 0);
    bottom_layout->setSpacing(4);
    bottom_layout->addWidget(console, 1);
    bottom_layout->addLayout(input_row);

    auto* vertical = new QSplitter(Qt::Vertical);
    vertical->addWidget(panes);
    vertical->addWidget(bottom);
    vertical->setStretchFactor(0, 3);
    vertical->setStretchFactor(1, 1);
    vertical->setSizes({460, 220});

    root->addLayout(top);
    root->addWidget(vertical, 1);
    setCentralWidget(central);

    status = new QLabel;
    statusBar()->addWidget(status);
}

void FinderWindow::refresh(){
    QString pwd = to_qt(fs.pwd());
    path_label->setText(pwd);
    prompt->setText(pwd + " $");
    setWindowTitle("VirtualFS Finder — " + pwd);
    up_button->setEnabled(pwd != "/");

    QFileIconProvider icons;
    std::vector<VirtualFS::FSNode> nodes = fs.ls();
    std::stable_partition(nodes.begin(), nodes.end(), [](const VirtualFS::FSNode& node){
        return node.is_directory;
    });

    view->clear();
    for(const auto& node : nodes){
        QIcon icon = icons.icon(node.is_directory ? QFileIconProvider::Folder : QFileIconProvider::File);
        auto* item = new QListWidgetItem(icon, to_qt(node.name));
        item->setData(IS_DIR_ROLE, node.is_directory);
        item->setData(PATH_ROLE, to_qt(node.path));
        if(node.is_directory){
            item->setToolTip(to_qt(node.path));
        }
        else{
            item->setToolTip(to_qt(node.path) + "\n→ " + to_qt(node.real_path));
        }
        view->addItem(item);
    }

    sidebar->clear();
    auto* root_item = new QTreeWidgetItem(sidebar, {"/"});
    root_item->setIcon(0, icons.icon(QFileIconProvider::Folder));
    root_item->setData(0, PATH_ROLE, "/");
    if(fs.pwd() == "/"){
        sidebar->setCurrentItem(root_item);
    }
    fill_sidebar(root_item, "/");
    sidebar->expandAll();

    status->setText(QString("Объектов: %1").arg(nodes.size()));
}

void FinderWindow::fill_sidebar(QTreeWidgetItem* parent, const std::string& path){
    QFileIconProvider icons;
    for(const auto& node : fs.ls(path)){
        if(!node.is_directory){
            continue;
        }
        auto* item = new QTreeWidgetItem(parent, {to_qt(node.name)});
        item->setIcon(0, icons.icon(QFileIconProvider::Folder));
        item->setData(0, PATH_ROLE, to_qt(node.path));
        if(node.path == fs.pwd()){
            sidebar->setCurrentItem(item);
        }
        fill_sidebar(item, node.path);
    }
}

void FinderWindow::execute(const QString& line){
    QStringList args = QProcess::splitCommand(line.trimmed());
    if(args.isEmpty()){
        return;
    }
    print(to_qt(fs.pwd()) + " $ " + line.trimmed());
    QString cmd = args.takeFirst();

    try{
        run_command(cmd, args);
    }
    catch(const std::exception& e){
        print_error(QString::fromUtf8(e.what()));
    }
    refresh();
}

void FinderWindow::run_command(const QString& cmd, const QStringList& args){
    auto arg = [&args](int index){
        return args.value(index).toStdString();
    };

    if(cmd == "ls"){
        std::vector<VirtualFS::FSNode> nodes = fs.ls(arg(0));
        if(nodes.empty()){
            print("(пусто)");
            return;
        }
        QStringList names;
        for(const auto& node : nodes){
            names << to_qt(node.name) + (node.is_directory ? "/" : "");
        }
        print(names.join("  "));
    }
    else if(cmd == "mkdir"){
        if(args.isEmpty()){
            throw std::invalid_argument("mkdir: укажите путь");
        }
        for(const QString& path : args){
            fs.mkdir(path.toStdString());
        }
    }
    else if(cmd == "touch"){
        if(args.size() == 1){
            fs.touch(arg(0));
        }
        else if(args.size() == 2){
            fs.touch(arg(0), arg(1));
        }
        else{
            throw std::invalid_argument("touch: использование touch <путь> [реальный_файл]");
        }
    }
    else if(cmd == "cat"){
        if(args.size() != 1){
            throw std::invalid_argument("cat: укажите один файл");
        }
        QString text = to_qt(fs.cat(arg(0)));
        preview->setPlainText(text);
        if(text.endsWith('\n')){
            text.chop(1);
        }
        print(text);
    }
    else if(cmd == "cd"){
        fs.cd(args.isEmpty() ? "/" : arg(0));
    }
    else if(cmd == "pwd"){
        print(to_qt(fs.pwd()));
    }
    else if(cmd == "rm"){
        if(args.isEmpty()){
            throw std::invalid_argument("rm: укажите путь");
        }
        for(const QString& path : args){
            fs.rm(path.toStdString());
        }
    }
    else if(cmd == "mv"){
        if(args.size() != 2){
            throw std::invalid_argument("mv: использование mv <старый_путь> <новый_путь>");
        }
        fs.mv(arg(0), arg(1));
    }
    else if(cmd == "clear"){
        console->clear();
    }
    else if(cmd == "help"){
        print("ls [путь]                      содержимое директории\n"
              "mkdir <путь>...                создать директорию\n"
              "touch <путь> [реальный_файл]   прикрепить реальный файл к VFS\n"
              "cat <файл>                     показать содержимое файла\n"
              "cd [путь]                      перейти в директорию (без аргумента — в /)\n"
              "pwd                            текущий путь\n"
              "rm <путь>...                   удалить из VFS, реальный файл не трогается\n"
              "mv <старый> <новый>            переместить или переименовать файл\n"
              "clear                          очистить консоль\n"
              "↑/↓ — история команд, Tab — автодополнение, Delete — удалить выбранное");
    }
    else{
        throw std::invalid_argument(("Неизвестная команда: " + cmd + ". Введите help").toStdString());
    }
}

void FinderWindow::print(const QString& text){
    console->appendPlainText(text);
}

void FinderWindow::print_error(const QString& text){
    console->appendHtml("<span style=\"color:#d0342c\">" + text.toHtmlEscaped() + "</span>");
}

void FinderWindow::open_item(QListWidgetItem* item){
    if(item == nullptr){
        return;
    }
    if(item->data(IS_DIR_ROLE).toBool()){
        execute("cd " + quote(item->text()));
    }
    else{
        execute("cat " + quote(item->text()));
    }
}

void FinderWindow::show_file(const std::string& path){
    try{
        preview->setPlainText(to_qt(fs.cat(path)));
    }
    catch(const std::exception& e){
        preview->setPlainText(QString::fromUtf8(e.what()));
    }
}

void FinderWindow::complete(){
    QString text = command->text();
    int start = static_cast<int>(text.lastIndexOf(' ')) + 1;
    QString word = text.mid(start);

    QStringList matches;
    if(start == 0){
        for(const QString& name : COMMANDS){
            if(name.startsWith(word)){
                matches << name + " ";
            }
        }
    }
    else{
        int slash = static_cast<int>(word.lastIndexOf('/'));
        QString dir_part = slash >= 0 ? word.left(slash + 1) : QString();
        QString name_part = slash >= 0 ? word.mid(slash + 1) : word;

        std::string list_path;
        if(dir_part == "/"){
            list_path = "/";
        }
        else if(!dir_part.isEmpty()){
            list_path = dir_part.chopped(1).toStdString();
        }

        std::vector<VirtualFS::FSNode> nodes;
        try{
            nodes = fs.ls(list_path);
        }
        catch(const std::exception&){
            return;
        }
        for(const auto& node : nodes){
            QString name = to_qt(node.name);
            if(name.startsWith(name_part)){
                matches << dir_part + name + (node.is_directory ? "/" : "");
            }
        }
    }

    if(matches.size() == 1){
        command->setText(text.left(start) + matches.first());
    }
    else if(matches.size() > 1){
        print(matches.join("  "));
    }
}

QString FinderWindow::child_path(const QString& name) const{
    QString pwd = to_qt(fs.pwd());
    return pwd == "/" ? "/" + name : pwd + "/" + name;
}

bool FinderWindow::eventFilter(QObject* obj, QEvent* event){
    if(event->type() != QEvent::KeyPress){
        return QMainWindow::eventFilter(obj, event);
    }
    auto* key = static_cast<QKeyEvent*>(event);

    if(obj == command){
        if(key->key() == Qt::Key_Up){
            if(history_pos > 0){
                history_pos--;
                command->setText(history[history_pos]);
            }
            return true;
        }
        if(key->key() == Qt::Key_Down){
            if(history_pos < history.size() - 1){
                history_pos++;
                command->setText(history[history_pos]);
            }
            else{
                history_pos = static_cast<int>(history.size());
                command->clear();
            }
            return true;
        }
        if(key->key() == Qt::Key_Tab){
            complete();
            return true;
        }
    }

    if(obj == view && view->currentItem() != nullptr){
        if(key->key() == Qt::Key_Delete || key->key() == Qt::Key_Backspace){
            execute("rm " + quote(view->currentItem()->text()));
            return true;
        }
        if(key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter){
            open_item(view->currentItem());
            return true;
        }
    }

    return QMainWindow::eventFilter(obj, event);
}

void FinderWindow::dragEnterEvent(QDragEnterEvent* event){
    if(event->mimeData()->hasUrls()){
        event->acceptProposedAction();
    }
}

void FinderWindow::dropEvent(QDropEvent* event){
    for(const QUrl& url : event->mimeData()->urls()){
        QFileInfo info(url.toLocalFile());
        if(!info.isFile()){
            print_error("Прикрепить можно только файл: " + info.absoluteFilePath());
            continue;
        }
        execute("touch " + quote(child_path(info.fileName())) + " " + quote(info.absoluteFilePath()));
    }
    event->acceptProposedAction();
}

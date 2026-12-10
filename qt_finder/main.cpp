#include <QApplication>
#include <QDir>
#include "FinderWindow.hpp"

int main(int argc, char* argv[]){
    QApplication app(argc, argv);
    QDir::setCurrent(QStringLiteral(LAB_ROOT));

    FinderWindow window;
    window.resize(1150, 720);
    window.show();

    return app.exec();
}

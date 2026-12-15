#include "app/Application.h"
#include "miaolan_version.h"

#include <QApplication>
#include <QCoreApplication>
#include <QString>

int main(int argc, char *argv[])
{
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);

    QCoreApplication::setApplicationName(QStringLiteral("miaolan"));
    QCoreApplication::setOrganizationName(QStringLiteral("miaolan"));
    QCoreApplication::setApplicationVersion(QStringLiteral(MIAOLAN_VERSION));

    miaolan::Application app(argc, argv);
    return app.run();
}

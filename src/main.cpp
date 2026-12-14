#include "window.hpp"

#include <QApplication>
#include <QMessageBox>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("CircuitRelay");
    QCoreApplication::setApplicationName("CircuitRelay");
    try {
        relay::Store store(relay::Store::defaultPath());
        relay::Window window(store);
        window.show();
        return app.exec();
    } catch (const std::exception &error) {
        QMessageBox::critical(nullptr, "Circuit Relay", QString::fromUtf8(error.what()));
        return 1;
    }
}

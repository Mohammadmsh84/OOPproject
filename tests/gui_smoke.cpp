#include "arena.hpp"
#include "window.hpp"

#include <QApplication>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>

namespace {
void require(bool accepted, const char *description)
{
    if (!accepted) throw std::runtime_error(description);
}

QPushButton *button(QWidget *widget, const QString &text)
{
    for (auto *b : widget->findChildren<QPushButton *>())
        if (b->isVisible() && b->text() == text) return b;
    return nullptr;
}

void click(QWidget *widget, const QString &text)
{
    auto *b = button(widget, text);
    if (!b || !b->isEnabled()) throw std::runtime_error(("Unavailable button: " + text).toStdString());
    b->click();
    QApplication::processEvents();
}

QList<QLineEdit *> fields(QWidget *widget)
{
    auto list = widget->findChildren<QLineEdit *>();
    list.removeIf([](QLineEdit *edit) { return !edit->isVisible(); });
    return list;
}

int solve(QWidget *widget)
{
    const QRegularExpression expression("^(\\d+) ([+×−]) (\\d+) = \\?$");
    for (auto *label : widget->findChildren<QLabel *>()) {
        if (!label->isVisible()) continue;
        const auto match = expression.match(label->text());
        if (!match.hasMatch()) continue;
        const int a = match.captured(1).toInt();
        const int b = match.captured(3).toInt();
        return match.captured(2) == "+" ? a + b : match.captured(2) == "×" ? a * b : a - b;
    }
    throw std::runtime_error("CAPTCHA field is unavailable");
}

void run(relay::Store &store)
{
    const relay::Captcha known{"1 + 1 = ?", 2};
    const auto rival = store.registerPlayer({"rival", "Rival", "rival@example.com", "Rival!73", "Rival!73",
        0, "blue", "blue"}, known, "2");
    relay::Window window(store);
    window.show();
    QApplication::processEvents();
    const QString screenshot = qEnvironmentVariable("CIRCUIT_RELAY_SCREENSHOTS");
    if (!screenshot.isEmpty()) require(window.grab().save(screenshot + "/welcome.png"), "Write welcome screenshot");
    click(&window, "Create account");
    const auto form = fields(&window);
    require(form.size() == 8, "Sign up presents all required fields");
    const QStringList answers{"pilot", "Pilot", "pilot@example.com", "Pilot!73", "Pilot!73", "Blue", "Blue", QString::number(solve(&window))};
    for (int i = 0; i < form.size(); ++i) form.at(i)->setText(answers.at(i));
    click(&window, "Create account");
    require(store.players().size() == 2, "Qt registration persists a player");
    const auto player = store.login("pilot", "Pilot!73");
    require(player.deck.size() == 20, "Qt registration adds the starter deck");
    click(&window, "Match history");
    auto *table = window.centralWidget()->findChild<QTableWidget *>();
    require(table && table->rowCount() == 0, "Qt history handles an empty account");
    click(&window, "Back");
    click(&window, "Cards & shop");
    table = window.centralWidget()->findChild<QTableWidget *>();
    require(table && table->rowCount() >= 30, "Qt shop lists normal and special cards");
    click(&window, "Back");
    click(&window, "Play");

    bool setupAccepted = false;
    bool walletError = false;
    QTimer driver;
    QObject::connect(&driver, &QTimer::timeout, &window, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog) return;
        if (dialog->windowTitle() == "Second player") {
            const auto login = fields(dialog);
            if (login.size() == 2) {
                login[0]->setText("rival");
                login[1]->setText("Rival!73");
                button(dialog, "Continue")->click();
            }
        } else if (dialog->windowTitle() == "Set stake and characters") {
            if (auto *stake = dialog->findChild<QSpinBox *>()) {
                stake->setValue(500);
                button(dialog, "Start battle")->click();
                for (auto *label : dialog->findChildren<QLabel *>())
                    if (label->text().contains("enough coins")) walletError = true;
                stake->setValue(25);
                button(dialog, "Start battle")->click();
                setupAccepted = true;
            }
        }
    });
    driver.start(30);
    click(&window, "Coin wager");
    driver.stop();
    require(walletError && setupAccepted, "Qt validates and reserves an equal stake");
    auto *arena = window.centralWidget();
    auto cells = arena->findChildren<QPushButton *>("laneCell");
    require(cells.size() == 42, "Qt duel exposes both 21-cell lanes");
    require(store.player(player.id).coins == 375 && store.player(rival.id).coins == 375, "Wager debits both Qt players");

    auto cards = arena->findChildren<QPushButton *>("handCard");
    cards.removeIf([](QPushButton *card) { return !card->isVisible(); });
    require(cards.size() == 10, "Both Qt hands have five visible cards");
    bool placed = false;
    for (auto *card : cards) {
        if (!card->isCheckable() || !card->text().contains("Attack")) continue;
        const int first = cards.indexOf(card) < 5 ? 0 : 21;
        card->click();
        for (int i = first; i < first + 17; ++i) {
            if (cells[i]->property("cellState") != "empty") continue;
            cells[i]->click();
            if (cells[i]->property("cellState") != "empty") { placed = true; break; }
        }
        if (placed) break;
    }
    require(placed, "Qt placement updates lane cells");
    QApplication::processEvents();
    if (!screenshot.isEmpty()) require(window.grab().save(screenshot + "/battle.png"), "Write battle screenshot");

    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, &window, [] {
        auto *question = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (question && question->button(QMessageBox::Yes)) question->button(QMessageBox::Yes)->click();
    });
    closer.start(20);
    click(&window, "Exit match");
    closer.stop();
    require(store.player(player.id).coins == 400 && store.player(rival.id).coins == 400, "Exit through Qt refunds both players");
    window.close();
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp.path());
    QCoreApplication::setOrganizationName("CircuitRelaySmoke");
    QCoreApplication::setApplicationName("CircuitRelaySmoke");
    try {
        relay::Store store(tmp.filePath("players.json"));
        run(store);
        std::cout << "Qt registration, history, shop, wager and placement passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

#include "arena.hpp"
#include "window.hpp"

#include <QApplication>
#include <QCryptographicHash>
#include <QDialog>
#include <QEnterEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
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

void checkMedia()
{
    QSet<QByteArray> sounds;
    QSet<QByteArray> faces;
    for (const auto &card : relay::initialCards()) {
        const auto wave = relay::Audio::cardWave(card);
        require(wave.startsWith("RIFF") && wave.mid(8, 4) == "WAVE" && wave.size() > 9000,
                "Each effect must contain a playable PCM wave");
        sounds.insert(QCryptographicHash::hash(wave, QCryptographicHash::Sha256));
        const auto image = relay::cardArt(card);
        require(!image.isNull() && image.width() >= 200, "Card portrait missing from Qt resources");
        const auto pixels = image.toImage().convertToFormat(QImage::Format_RGB32);
        const QByteArrayView data(reinterpret_cast<const char *>(pixels.constBits()), pixels.sizeInBytes());
        faces.insert(QCryptographicHash::hash(data, QCryptographicHash::Sha256));
    }
    require(sounds.size() == 34 && faces.size() == 34, "Default cards have individual sounds and portraits");
}

void enter(QWidget *widget)
{
    const QPoint point = widget->rect().center();
    QEnterEvent event(point, widget->mapTo(widget->window(), point), widget->mapToGlobal(point));
    QApplication::sendEvent(widget, &event);
}

void checkHiddenHand()
{
    const auto cards = relay::initialCards();
    relay::Match match({"Pilot", 0, 100, cards, false}, {"CPU", 1, 100, cards, true}, false, true, 37);
    relay::Arena arena(match, [] {}, [] {});
    arena.resize(900, 690);
    arena.show();
    QApplication::processEvents();
    const auto *title = arena.findChild<QLabel *>("abilityName");
    const auto buttons = arena.findChildren<QPushButton *>("handCard");
    require(buttons.size() == 10, "A solo duel starts with two hands");
    enter(buttons[0]);
    const auto visible = title->text();
    for (int i = 5; i < 10; ++i) {
        enter(buttons[i]);
        require(title->text() == visible && buttons[i]->accessibleName() == QString("Card %1").arg(i - 4),
                "Computer hand stays hidden on hover and in accessibility text");
    }
}

bool placeAttack(QWidget *arena, const QList<QPushButton *> &cells, int start)
{
    for (auto *card : arena->findChildren<QPushButton *>("handCard")) {
        if (!card->isVisible() || !card->isCheckable() || !card->text().endsWith("\nAttack")) continue;
        const int offset = card->y() < cells.first()->y() ? 0 : relay::laneSize;
        card->click();
        for (int j = 0; j < relay::laneSize; ++j) {
            auto *cell = cells[offset + (start + j) % relay::laneSize];
            if (cell->property("cellState") != "empty") continue;
            cell->click();
            if (cell->property("cellState") != "empty") {
                QApplication::processEvents();
                return true;
            }
        }
    }
    return false;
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
    if (!screenshot.isEmpty()) require(window.grab().save(screenshot + "/menu.png"), "Write menu screenshot");
    click(&window, "Match history");
    auto *table = window.centralWidget()->findChild<QTableWidget *>();
    require(table && table->rowCount() == 0, "Qt history handles an empty account");
    click(&window, "Back");
    click(&window, "Cards & shop");
    table = window.centralWidget()->findChild<QTableWidget *>();
    require(table && table->rowCount() >= 30, "Qt shop lists normal and special cards");
    table->selectRow(2);
    QApplication::processEvents();
    click(&window, "Preview card sound");
    if (!screenshot.isEmpty()) require(window.grab().save(screenshot + "/shop.png"), "Write shop screenshot");
    click(&window, "Back");
    click(&window, "Play");
    click(&window, "Solo campaign");
    if (!screenshot.isEmpty()) require(window.grab().save(screenshot + "/campaign.png"), "Write campaign screenshot");
    click(&window, "Back");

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
    auto *dock = arena->findChild<QFrame *>("abilityDock");
    auto *title = arena->findChild<QLabel *>("abilityName");
    auto *detail = arena->findChild<QLabel *>("abilityText");
    require(dock && title && detail, "Ability panel is available");
    for (auto *card : cards) {
        enter(card);
        require(title->text().startsWith(card->text().section('\n', 0, 0)) && !detail->text().isEmpty(),
                "Hover describes each unplayed card");
        require(!card->geometry().intersects(dock->geometry()) && card->toolTip().isEmpty(),
                "Ability text stays outside the card rows");
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(card, &leave);
    }
    const auto restingTitle = title->text();
    enter(cells.first());
    require(title->text() == restingTitle && cells.first()->toolTip().isEmpty(), "Lane cells have no hover popover");
    require(placeAttack(arena, cells, 1), "Qt placement updates lane cells");
    require(placeAttack(arena, cells, 3), "Second player can respond");
    for (auto *cell : cells) {
        if (cell->property("cellState") == "allied" || cell->property("cellState") == "opposing") {
            const auto prior = title->text();
            enter(cell);
            require(title->text() == prior && cell->toolTip().isEmpty(), "Played card stays click-only");
            cell->click();
            require(title->text().startsWith("Lane"), "Placed card can still be inspected by clicking");
            break;
        }
    }
    for (int start : {9, 14, 16, 7}) {
        if (!placeAttack(arena, cells, start)) break;
    }
    for (auto *card : arena->findChildren<QPushButton *>("handCard")) {
        if (card->isVisible() && card->isCheckable() && card->text().contains("Attack")) {
            enter(card);
            if (detail->text().contains("affinity")) break;
        }
    }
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
        checkMedia();
        checkHiddenHand();
        relay::Store store(tmp.filePath("players.json"));
        run(store);
        std::cout << "Qt registration, history, shop, wager and placement passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

#include "window.hpp"
#include "arena.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <algorithm>
#include <limits>

namespace relay {
namespace {
QLabel *label(const QString &text, const char *role = nullptr)
{
    auto *result = new QLabel(text);
    result->setTextFormat(Qt::PlainText);
    result->setWordWrap(true);
    if (role) result->setObjectName(role);
    return result;
}

QPushButton *action(const QString &text, const QObject *context, std::function<void()> call, bool primary = false)
{
    auto *button = new QPushButton(text);
    if (primary) button->setObjectName("primary");
    QObject::connect(button, &QPushButton::clicked, context, std::move(call));
    return button;
}

QLineEdit *field(QFormLayout *form, const QString &name, const QString &value = {}, bool secret = false)
{
    auto *input = new QLineEdit(value);
    input->setMaxLength(256);
    if (secret) input->setEchoMode(QLineEdit::Password);
    form->addRow(name, input);
    return input;
}

QComboBox *choice(QFormLayout *form, const QString &name, const QStringList &options)
{
    auto *box = new QComboBox;
    box->addItems(options);
    form->addRow(name, box);
    return box;
}

QSpinBox *integer(QFormLayout *form, const QString &name, int min, int max, int value)
{
    auto *spin = new QSpinBox;
    spin->setRange(min, max);
    spin->setValue(value);
    form->addRow(name, spin);
    return spin;
}

QStringList factionNames()
{
    return {factions[0], factions[1], factions[2], factions[3]};
}

QVBoxLayout *panel(QVBoxLayout *parent, int width = 660)
{
    auto *widget = new QFrame;
    widget->setObjectName("panel");
    if (width > 0) widget->setMaximumWidth(width);
    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(26, 22, 26, 24);
    layout->setSpacing(13);
    parent->addWidget(widget, 0, width > 0 ? Qt::AlignHCenter : Qt::Alignment{});
    return layout;
}

QFormLayout *formOn(QVBoxLayout *parent)
{
    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    form->setHorizontalSpacing(18);
    form->setVerticalSpacing(10);
    parent->addLayout(form);
    return form;
}

QTableWidget *table(QVBoxLayout *layout, const QStringList &headings)
{
    auto *t = new QTableWidget(0, headings.size());
    t->setHorizontalHeaderLabels(headings);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setStretchLastSection(true);
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(36);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setAlternatingRowColors(true);
    t->setMinimumHeight(250);
    layout->addWidget(t, 1);
    return t;
}

void addRow(QTableWidget *table, const QStringList &cells, int id = 0)
{
    const int row = table->rowCount();
    table->insertRow(row);
    for (int i = 0; i < cells.size(); ++i) {
        auto *item = new QTableWidgetItem(cells.at(i));
        if (i == 0) item->setData(Qt::UserRole, id);
        table->setItem(row, i, item);
    }
}

int selectedCard(const QTableWidget *table)
{
    const int row = table->currentRow();
    const auto *item = row >= 0 ? table->item(row, 0) : nullptr;
    return item ? item->data(Qt::UserRole).toInt() : 0;
}

void buttons(QDialog &dialog, QVBoxLayout *parent, const QString &accept, std::function<void()> callback)
{
    auto *bar = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bar->button(QDialogButtonBox::Ok)->setText(accept);
    bar->button(QDialogButtonBox::Ok)->setObjectName("primary");
    QObject::connect(bar, &QDialogButtonBox::accepted, &dialog, std::move(callback));
    QObject::connect(bar, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    parent->addWidget(bar);
}

void inDialog(const std::function<void()> &call, QLabel *error)
{
    try { call(); } catch (const std::exception &exception) { error->setText(QString::fromUtf8(exception.what())); }
}

QVBoxLayout *dialogLayout(QDialog &dialog, const QString &title)
{
    dialog.setWindowTitle(title);
    dialog.setMinimumWidth(440);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->addWidget(label(title, "sectionTitle"));
    return layout;
}

QString receiptText(const Player &player, const Reward &reward)
{
    QString line = QString("%1 · Level %2 · %3/%4 XP · %5 coins\nEarned %6 XP · Net coins %7")
        .arg(player.nickname).arg(player.level).arg(player.xp).arg(xpTarget(player.level)).arg(player.coins)
        .arg(reward.xp).arg(reward.coins);
    if (reward.levelUps) line += QString("\nCongratulations! %1 level-up(s), with bonus coins.").arg(reward.levelUps);
    if (reward.upgraded) line += "\nA played card gained one level.";
    return line;
}
}

namespace {
class MenuButton : public QPushButton {
public:
    MenuButton(const QString &name, const QPixmap &picture, const QColor &accent)
        : QPushButton(name), picture_(picture), accent_(accent)
    {
        setMinimumHeight(98);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setCursor(Qt::PointingHandCursor);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 10, 10);
        p.setClipPath(clip);
        p.fillRect(rect(), QColor("#101124"));
        cover(p, QRectF(width() * .42, 0, width() * .58, height()), picture_);
        QLinearGradient shade(0, 0, width(), 0);
        shade.setColorAt(.38, QColor("#101124"));
        shade.setColorAt(.86, QColor(22, 16, 43, underMouse() ? 5 : 63));
        p.fillRect(rect(), shade);
        const int center = height() / 2;
        p.fillRect(1, center - 21, 4, 42, accent_);
        p.setPen(isDown() ? accent_ : Qt::white);
        auto font = p.font();
        font.setPixelSize(22);
        font.setBold(true);
        p.setFont(font);
        p.drawText(rect().adjusted(25, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft, text());
        p.setClipping(false);
        p.setPen(QPen(underMouse() || hasFocus() ? accent_ : QColor("#454164"), 1.5));
        p.drawPath(clip);
    }
private:
    QPixmap picture_;
    QColor accent_;
};

void characterPreview(QBoxLayout *row, QComboBox *selector)
{
    auto *column = new QVBoxLayout;
    auto *preview = new QLabel;
    auto *effect = label({}, "status");
    effect->setAlignment(Qt::AlignCenter);
    const auto refresh = [=] {
        const int faction = selector->currentIndex();
        preview->setPixmap(portrait(heroArt(faction), QSize(160, 160), factionColor(faction)));
        effect->setText(QString("%1\n+4 matching attack DMG").arg(factions[faction]));
    };
    QObject::connect(selector, &QComboBox::currentIndexChanged, preview, refresh);
    refresh();
    column->addWidget(preview, 0, Qt::AlignHCenter);
    column->addWidget(effect);
    row->addLayout(column, 1);
}
}

Window::Window(Store &store) : store_(store)
{
    setWindowTitle("Circuit Relay");
    setMinimumSize(900, 690);
    resize(1240, 800);
    setWindowIcon(QIcon(relayMark(96)));
    connect(&clock_, &QTimer::timeout, this, [this] { guarded([this] { tick(); }); });
    applySettings();
    showWelcome();
}

Window::~Window() = default;

void Window::closeEvent(QCloseEvent *event)
{
    if (!match_) { event->accept(); return; }
    const int interval = clock_.isActive() ? clock_.interval() : -1;
    clock_.stop();
    if (QMessageBox::question(this, "Quit Circuit Relay", "Exit the current battle?") != QMessageBox::Yes) {
        if (interval > 0) clock_.start(interval);
        event->ignore();
        return;
    }
    try {
        store_.refundWager(ticket_);
        event->accept();
    } catch (const std::exception &error) {
        if (interval > 0) clock_.start(interval);
        QMessageBox::warning(this, "Save error", QString::fromUtf8(error.what()));
        event->ignore();
    }
}

void Window::applySettings()
{
    const bool plum = settings_.value("theme", 0).toInt() == 1;
    const QString bg = plum ? "#1b1025" : "#0a0c1a";
    const QString panelColor = plum ? "#251930" : "#11132a";
    const QString raised = plum ? "#32203f" : "#191d37";
    const QString border = plum ? "#734371" : "#383b5f";
    const QString accent = plum ? "#ffae6c" : "#52eee6";
    setStyleSheet(QString(R"(
        QWidget {background:%1; color:#e4edf5; font-family:"Inter","Segoe UI","DejaVu Sans"; font-size:14px;}
        QDialog {background:%1;}
        QLabel, QCheckBox {background:transparent;}
        QLabel#brand {color:%5; font-size:17px; font-weight:750;}
        QLabel#heroTitle, QLabel#heroSecond {font-size:81px; font-style:italic; font-weight:900; color:#fafcff;}
        QLabel#heroSecond {color:%5;}
        QLabel#turn {font-size:19px; font-weight:750;}
        QLabel#abilityName {font-size:16px; font-weight:750; color:%5;}
        QLabel#abilityText {font-size:13px; color:#e4e6f4;}
        QFrame#abilityDock {background:%2; border:1px solid %4; border-radius:10px;}
        QLabel#shopName {font-size:21px; font-weight:750; color:white;}
        QLabel#status {font-size:13px;}
        QFrame#shopPreview {background:%2; border:1px solid %4; border-radius:10px;}
        QComboBox QAbstractItemView {background:%2; color:#f6f7ff; selection-background-color:#393c66;}
        QLabel#sectionTitle {font-size:28px; font-weight:750;}
        QLabel#muted {color:#b4c3d4; font-size:15px;}
        QLabel#status {color:%5; font-weight:650;}
        QFrame#panel {background:%2; border:1px solid %4; border-radius:14px;}
        QPushButton, QComboBox, QLineEdit, QSpinBox {background:%3; border:1px solid %4; border-radius:8px;
            padding:8px 11px; min-height:20px; selection-background-color:#335766;}
        QPushButton {font-weight:650; padding:8px 15px;}
        QPushButton:hover {border-color:%5;}
        QPushButton:focus, QComboBox:focus, QLineEdit:focus, QSpinBox:focus {border:1px solid %5;}
        QPushButton:disabled {color:#788a9d; border-color:%4;}
        QPushButton#primary {background:%5; color:#12222d; border-color:%5; font-weight:800;}
        QPushButton#primary:hover {background:#d2f6ec;}
        QPushButton#primary:disabled {background:%3; border-color:%4; color:#788a9d;}
        QPushButton[launch=true] {font-size:17px; min-height:32px; border-radius:6px; font-weight:750;}
        QPushButton#handCard {font-size:11px; padding:5px; background:%2;}
        QPushButton#handCard:checked {border:2px solid %5; background:%3;}
        QPushButton#laneCell {font-size:13px; color:#aab5d7; padding:0px; border-radius:5px; min-height:52px;}
        QPushButton#laneCell[cellState=gap] {background:#2c2230; color:#f796a7; border-color:#694454;}
        QPushButton#laneCell[cellState=allied] {background:#103846; color:#7ffff5; border-color:#30d3da;}
        QPushButton#laneCell[cellState=opposing] {background:#401c3e; color:#ffb3da; border-color:#ff529b;}
        QPushButton#laneCell[cellState=broken] {background:#302e3a; color:#abb2bf;}
        QPushButton#laneCell[timeline=true] {border:2px solid #fff3a7; color:#fff3a7;}
        QProgressBar {background:%3; border:1px solid %4; border-radius:7px; color:#f5fbff;
            min-height:22px; text-align:center; font-size:12px; font-weight:750;}
        QProgressBar::chunk {background:#397c78; border-radius:6px;}
        QTableWidget {background:%2; alternate-background-color:%3; gridline-color:%4;
            selection-background-color:#264265; selection-color:white; border:1px solid %4;}
        QHeaderView::section {background:%3; padding:8px; border:1px solid %4; font-weight:750;}
        QToolTip {color:#e4edf5; background:#172a38; border:1px solid #587888;}
    )").arg(bg, panelColor, raised, border, accent));
    audio_.apply(settings_.value("track", 0).toInt(), settings_.value("musicVolume", 25).toInt(),
                 settings_.value("effectsVolume", 60).toInt(), settings_.value("musicEnabled", true).toBool(),
                 settings_.value("effectsEnabled", true).toBool());
}

QVBoxLayout *Window::page(const QString &title, const QString &detail, std::function<void()> back)
{
    auto *old = takeCentralWidget();
    if (old) { old->hide(); old->deleteLater(); }
    page_ = new CityBackdrop(title.isEmpty() ? CityBackdrop::Title : CityBackdrop::Menu);
    page_->setProperty("plum", settings_.value("theme", 0).toInt() == 1);
    setCentralWidget(page_);
    auto *root = new QVBoxLayout(page_);
    root->setContentsMargins(34, 24, 34, 22);
    root->setSpacing(15);
    auto *toolbar = new QHBoxLayout;
    auto *mark = label({});
    mark->setPixmap(relayMark(44));
    toolbar->addWidget(mark);
    if (!title.isEmpty()) toolbar->addWidget(label("CIRCUIT RELAY", "brand"), 1);
    else toolbar->addStretch();
    if (back) toolbar->addWidget(action("Back", this, std::move(back)));
    root->addLayout(toolbar);
    if (!title.isEmpty()) root->addWidget(label(title, "sectionTitle"));
    if (!detail.isEmpty()) root->addWidget(label(detail, "muted"));
    notice_ = label({}, "status");
    notice_->hide();
    root->addWidget(notice_);
    return root;
}

void Window::guarded(const std::function<void()> &call)
{
    try {
        call();
    } catch (const std::exception &error) {
        const auto text = QString::fromUtf8(error.what());
        if (arena_) {
            QMessageBox::warning(this, "Circuit Relay", text);
        } else if (notice_) {
            notice_->setText(text);
            notice_->show();
        }
    }
}

void Window::showWelcome()
{
    user_.clear();
    auto *root = page({});
    root->setContentsMargins(60, 32, 30, 40);
    root->addStretch(3);
    auto *title = label("CIRCUIT", "heroTitle");
    auto *second = label("RELAY", "heroSecond");
    for (auto *line : {title, second}) {
        line->setFixedHeight(92);
        line->setWordWrap(false);
        root->addWidget(line, 0, Qt::AlignLeft);
        root->addSpacing(-30);
    }
    root->addSpacing(12);
    root->addWidget(label("A turn-based card duel across 21 blocks.", "muted"));
    root->addSpacing(9);
    auto *login = action("Log in", this, [this] { showLogin(); }, true);
    auto *signup = action("Create account", this, [this] { showRegistration(); });
    for (auto *button : {login, signup}) {
        button->setFixedWidth(305);
        button->setProperty("launch", true);
        root->addWidget(button, 0, Qt::AlignLeft);
    }
    root->addStretch(5);
}

void Window::showLogin()
{
    auto *root = page("Log in", {}, [this] { showWelcome(); });
    root->addStretch();
    auto *box = panel(root, 520);
    auto *form = formOn(box);
    auto *username = field(form, "Username");
    auto *password = field(form, "Password", {}, true);
    auto *countdown = label({}, "status");
    box->addWidget(countdown);
    auto *login = action("Log in", this, [this, username, password] {
        guarded([&] {
            auto player = store_.login(username->text().trimmed(), password->text());
            user_ = player.id;
            if (player.admin) showAdmin(); else showHome();
        });
        password->clear();
    }, true);
    box->addWidget(login);
    box->addWidget(action("Forgot password", this, [this, username] { showRecovery(username->text().trimmed()); }));
    auto *timer = new QTimer(box->parentWidget());
    timer->setInterval(200);
    connect(timer, &QTimer::timeout, login, [this, username, login, countdown] {
        const int seconds = store_.waitSeconds(username->text().trimmed());
        countdown->setText(seconds ? QString("Try again in %1 seconds").arg(seconds) : QString());
        login->setEnabled(seconds == 0);
    });
    timer->start();
    connect(password, &QLineEdit::returnPressed, login, &QPushButton::click);
    username->setFocus();
    root->addStretch();
}

void Window::showRegistration()
{
    auto *root = page("Create account", {}, [this] { showWelcome(); });
    auto *box = panel(root);
    auto *f = formOn(box);
    auto *username = field(f, "Username");
    auto *nickname = field(f, "Nickname");
    auto *email = field(f, "Email");
    auto *password = field(f, "Password", {}, true);
    box->addWidget(action("Generate a password", this, [this, password] {
        const auto generated = Store::randomPassword();
        QMessageBox::information(this, "Generated password", "Save and retype this password in the confirmation field.\n\n" + generated);
        password->setText(generated);
    }));
    auto *confirm = field(f, "Confirm password", {}, true);
    auto *question = choice(f, "Security question", Store::questions());
    auto *answer = field(f, "Recovery answer", {}, true);
    auto *answerConfirm = field(f, "Confirm recovery answer", {}, true);
    auto captcha = std::make_shared<Captcha>(Captcha::generate());
    auto *challenge = label(captcha->question);
    auto *response = new QLineEdit;
    response->setMaxLength(14);
    f->addRow(challenge, response);
    const auto refresh = [captcha, challenge, response] {
        *captcha = Captcha::generate();
        challenge->setText(captcha->question);
        response->clear();
    };
    box->addWidget(action("New CAPTCHA", this, refresh));
    box->addWidget(action("Create account", this, [=] {
        guarded([&] {
            const Registration data{username->text().trimmed(), nickname->text(), email->text().trimmed(),
                password->text(), confirm->text(), question->currentIndex(), answer->text(), answerConfirm->text()};
            try { captcha->verify(response->text()); } catch (...) { refresh(); throw; }
            user_ = store_.registerPlayer(data, *captcha, response->text()).id;
            showHome("Starter pack opened. 20 cards were added to your collection and deck.");
        });
    }, true));
    root->addStretch();
}

void Window::showRecovery(const QString &username)
{
    auto *root = page("Reset password", {}, [this] { showLogin(); });
    auto *box = panel(root);
    auto *form = formOn(box);
    auto *user = field(form, "Username", username);
    auto *question = label("Load your recovery question.");
    box->addWidget(question);
    auto *load = action("Load question", this, [this, user, question] {
        guarded([&] { question->setText(store_.questionFor(user->text().trimmed())); });
    });
    box->addWidget(load);
    connect(user, &QLineEdit::textChanged, question, [question] { question->setText("Load your recovery question."); });
    auto *answer = field(form, "Recovery answer", {}, true);
    auto *password = field(form, "New password", {}, true);
    auto *confirm = field(form, "Confirm password", {}, true);
    box->addWidget(action("Reset and log in", this, [=] {
        guarded([&] {
            user_ = store_.recover(user->text().trimmed(), answer->text(), password->text(), confirm->text()).id;
            showHome("Password updated.");
        });
    }, true));
    if (!username.isEmpty()) load->click();
    root->addStretch();
}

void Window::showHome(const QString &message)
{
    opponent_.clear();
    const auto player = store_.player(user_);
    auto *root = page("Welcome, " + player.nickname);
    auto *statPanel = panel(root, 0);
    auto *stats = new QHBoxLayout;
    stats->addWidget(label(QString("LVL %1").arg(player.level), "sectionTitle"));
    stats->addSpacing(16);
    stats->addWidget(label(QString("%1 HP   ·   %2 coins").arg(maxHp(player.level)).arg(player.coins)));
    auto *xp = new QProgressBar;
    xp->setMaximum(xpTarget(player.level));
    xp->setValue(player.xp);
    xp->setFormat(QString("%1 / %2 XP").arg(player.xp).arg(xpTarget(player.level)));
    stats->addWidget(xp, 1);
    statPanel->addLayout(stats);
    if (!message.isEmpty()) {
        notice_->setText(message);
        notice_->show();
    }
    auto *grid = new QGridLayout;
    grid->setSpacing(12);
    const std::array<QString, 6> names{"Play", "Cards & shop", "Edit deck", "Match history", "Profile", "Settings"};
    const std::array<std::function<void()>, 6> routes{
        [this]{ showModes(); }, [this]{ showShop(); }, [this]{ showDeck(); },
        [this]{ showHistory(); }, [this]{ showProfile(); }, [this]{ showSettings(); }
    };
    const auto stock = initialCards();
    const int artIds[]{0, 19, 8, 13, 5, 23};
    for (int i = 0; i < int(names.size()); ++i) {
        const auto &card = stock.at(artIds[i]);
        auto *button = new MenuButton(names[i], cardArt(card), factionColor(card.faction));
        connect(button, &QPushButton::clicked, this, routes[i]);
        grid->addWidget(button, i / 2, i % 2);
    }
    root->addLayout(grid, 1);
    root->addWidget(action("Log out", this, [this] { showWelcome(); }), 0, Qt::AlignLeft);
}

void Window::showModes()
{
    auto *root = page("Play", {}, [this] { showHome(); });
    auto *box = panel(root);
    box->addWidget(action("Local duel", this, [this] { localSetup(false); }, true));
    box->addWidget(label("Two players share this device. Both log in with their own account.", "muted"));
    box->addWidget(action("Coin wager", this, [this] { localSetup(true); }));
    box->addWidget(label("Each player stakes the same amount of in-game coins.", "muted"));
    box->addWidget(action("Solo campaign", this, [this] { showCampaign(); }));
    box->addWidget(label("Four challengers and a boss. Progress is saved between stages.", "muted"));
    root->addStretch();
}

void Window::localSetup(bool wager)
{
    QDialog dialog(this);
    auto *box = dialogLayout(dialog, "Second player");
    auto *f = formOn(box);
    auto *name = field(f, "Username");
    auto *password = field(f, "Password", {}, true);
    auto *error = label({}, "status");
    box->addWidget(error);
    QString opponent;
    buttons(dialog, box, "Continue", [&] {
        inDialog([&] {
            auto player = store_.login(name->text().trimmed(), password->text());
            if (player.id == user_ || player.admin) throw RuleError("Log in with a different player account.");
            opponent = player.id;
            dialog.accept();
        }, error);
    });
    if (dialog.exec() != QDialog::Accepted) return;
    const auto first = store_.player(user_);
    const auto second = store_.player(opponent);
    QDialog setup(this);
    auto *layout = dialogLayout(setup, wager ? "Set stake and characters" : "Choose characters");
    auto *form = formOn(layout);
    auto *a = choice(form, first.nickname, factionNames());
    auto *b = choice(form, second.nickname, factionNames());
    b->setCurrentIndex(1);
    auto *previews = new QHBoxLayout;
    characterPreview(previews, a);
    characterPreview(previews, b);
    layout->addLayout(previews);
    auto *stake = wager ? integer(form, "Coins per player", 1, 1000000, 25) : nullptr;
    if (wager) layout->addWidget(label(QString("%1 has %2 coins · %3 has %4 coins")
        .arg(first.nickname).arg(first.coins).arg(second.nickname).arg(second.coins), "muted"));
    auto *setupError = label({}, "status");
    layout->addWidget(setupError);
    buttons(setup, layout, "Start battle", [&] {
        inDialog([&] {
            beginMatch(opponent, a->currentIndex(), b->currentIndex(), stake ? stake->value() : 0, 0);
            setup.accept();
        }, setupError);
    });
    setup.exec();
}

void Window::showCampaign()
{
    const auto player = store_.player(user_);
    auto *root = page("Solo campaign", "Win to advance. A defeat or draw returns you to stage 1.", [this] { showModes(); });
    auto *box = panel(root, 0);
    auto *map = new QHBoxLayout;
    for (int i = 0; i < int(stages.size()); ++i) {
        auto *stageBox = new QVBoxLayout;
        auto *icon = new QLabel;
        const bool current = i + 1 == player.stage;
        const QColor edge = current ? QColor("#53fcec") : QColor("#575879");
        icon->setPixmap(portrait(heroArt(i % 4, i == 4), QSize(132, 176), edge));
        stageBox->addWidget(icon, 0, Qt::AlignHCenter);
        auto *title = label(QString("%1. %2").arg(i + 1).arg(stages[i]));
        title->setAlignment(Qt::AlignCenter);
        stageBox->addWidget(title);
        const auto status = player.stage == 0 && i == 0 ? "Ready" : player.stage > i + 1 ?
            "Cleared" : player.stage == i + 1 ? "Current stage" : "Locked";
        auto *state = label(status, "muted");
        state->setAlignment(Qt::AlignCenter);
        stageBox->addWidget(state);
        map->addLayout(stageBox, 1);
    }
    box->addLayout(map);
    auto *resume = action("Continue campaign", this, [this, player] {
        guarded([&] { beginMatch({}, player.faction, 0, 0, player.stage); });
    }, true);
    resume->setEnabled(player.stage >= 1 && player.stage <= 5);
    box->addWidget(resume);
    box->addWidget(action("New campaign", this, [this, player] {
        QDialog dialog(this);
        auto *layout = dialogLayout(dialog, "Choose your character");
        auto *form = formOn(layout);
        auto *character = choice(form, "Character", factionNames());
        characterPreview(layout, character);
        if (player.stage > 0) layout->addWidget(label("Starting a new campaign replaces this checkpoint.", "muted"));
        auto *error = label({}, "status");
        layout->addWidget(error);
        buttons(dialog, layout, "Start campaign", [&] {
            inDialog([&] {
                store_.startCampaign(user_, character->currentIndex());
                dialog.accept();
            }, error);
        });
        if (dialog.exec() == QDialog::Accepted) showCampaign();
    }));
    root->addStretch();
}

void Window::showShop()
{
    auto *root = page("Cards & shop", {}, [this] { showHome(); });
    auto *balance = label({}, "status");
    root->addWidget(balance);
    auto *content = new QHBoxLayout;
    root->addLayout(content, 1);
    auto *list = new QVBoxLayout;
    content->addLayout(list, 1);
    auto *t = table(list, {"Card", "State", "Faction", "Effect", "Cost"});
    t->verticalHeader()->setDefaultSectionSize(58);
    t->setIconSize(QSize(46, 46));
    t->setShowGrid(false);
    t->horizontalHeader()->setStretchLastSection(false);
    t->horizontalHeader()->setMinimumSectionSize(90);
    t->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    t->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    auto *frame = new QFrame;
    frame->setObjectName("shopPreview");
    frame->setFixedWidth(306);
    auto *side = new QVBoxLayout(frame);
    side->setContentsMargins(16, 14, 16, 14);
    side->setSpacing(9);
    content->addWidget(frame);
    auto *picture = label({});
    auto *cardName = label({}, "shopName");
    auto *detail = label({});
    auto *nextLevel = label({}, "status");
    side->addWidget(picture, 0, Qt::AlignCenter);
    side->addWidget(cardName);
    side->addWidget(detail);
    side->addWidget(nextLevel);
    side->addStretch();
    auto *buy = new QPushButton("Buy selected card");
    auto *upgrade = new QPushButton("Upgrade selected card");
    buy->setObjectName("primary");
    upgrade->setObjectName("primary");
    auto *preview = action("Preview card sound", this, [=] {
        const int id = selectedCard(t);
        if (id) audio_.playCard(store_.card(id));
    });
    side->addWidget(preview);
    side->addWidget(buy);
    side->addWidget(upgrade);
    side->addWidget(action("Edit deck", this, [this] { showDeck(); }));
    const auto select = [=] {
        const int id = selectedCard(t);
        if (!id) return;
        const auto c = store_.card(id);
        const int level = store_.ownedLevel(user_, id);
        const auto actual = withLevel(c, level);
        picture->setPixmap(portrait(cardArt(c), QSize(262, 186), factionColor(c.faction)));
        cardName->setText(c.name);
        detail->setText(factions[c.faction] + "   /   " + effectName(c.effect) + "\n" + handDescription(actual, -1));
        const bool canUpgrade = level && level < maxCardLevel && (c.effect == Effect::Strike || c.effect == Effect::Heal);
        buy->setVisible(!level);
        upgrade->setVisible(canUpgrade);
        nextLevel->setVisible(canUpgrade || !level);
        if (!level) nextLevel->setText(QString("Unlock for %1 coins").arg(c.price));
        if (canUpgrade) {
            const auto next = withLevel(c, level + 1);
            const auto improvement = c.effect == Effect::Heal ? QString("+%1 HP").arg(next.damage) :
                QString("%1 power, %2 damage").arg(next.power).arg(next.damage);
            nextLevel->setText(QString("Next level · %1\n%2 coins · requires player level %3")
                .arg(improvement).arg(upgradePrice(c, level)).arg(requiredLevel(c, level)));
        }
    };
    const auto refresh = [=] {
        const int previous = selectedCard(t);
        const QSignalBlocker block(t);
        t->setRowCount(0);
        const auto player = store_.player(user_);
        balance->setText(QString("%1 coins · Player level %2").arg(player.coins).arg(player.level));
        int selected = 0;
        for (const auto &card : store_.catalog()) {
            if (isPhaseOneSpell(card.effect)) continue;
            const int level = player.owned.value(QString::number(card.id)).toInt();
            const auto cost = level == 0 ? QString::number(card.price) : level < maxCardLevel &&
                (card.effect == Effect::Strike || card.effect == Effect::Heal) ? QString::number(upgradePrice(card, level)) : "—";
            addRow(t, {card.name, level ? QString("Level %1").arg(level) : "Locked", factions[card.faction],
                       effectName(card.effect), cost}, card.id);
            t->item(t->rowCount() - 1, 0)->setIcon(QIcon(portrait(cardArt(card), QSize(46, 46), factionColor(card.faction))));
            if (card.id == previous) selected = t->rowCount() - 1;
        }
        t->selectRow(selected);
        select();
    };
    connect(t, &QTableWidget::itemSelectionChanged, this, select);
    connect(buy, &QPushButton::clicked, this, [=] {
        guarded([&] { store_.buy(user_, selectedCard(t)); refresh(); notice_->setText("Card unlocked."); notice_->show(); });
    });
    connect(upgrade, &QPushButton::clicked, this, [=] {
        guarded([&] { store_.upgrade(user_, selectedCard(t)); refresh(); notice_->setText("Card upgraded."); notice_->show(); });
    });
    refresh();
}

void Window::showDeck()
{
    const auto p = store_.player(user_);
    auto *root = page("Edit deck", "Select 20 unlocked cards, including at least 11 attacks.", [this] { showHome(); });
    auto *t = table(root, {"Use", "Card", "Effect", "Level"});
    t->setIconSize(QSize(36, 36));
    t->verticalHeader()->setDefaultSectionSize(46);
    const auto current = store_.fighter(user_, p.faction, false);
    std::vector<int> active;
    for (const auto &c : current.deck) active.push_back(c.id);
    for (const auto &c : store_.catalog()) {
        const int level = p.owned.value(QString::number(c.id)).toInt();
        if (!level || isPhaseOneSpell(c.effect)) continue;
        addRow(t, {"", c.name, effectName(c.effect), QString::number(level)}, c.id);
        t->item(t->rowCount() - 1, 1)->setIcon(QIcon(cardArt(c)));
        auto *cell = t->item(t->rowCount() - 1, 0);
        cell->setFlags(cell->flags() | Qt::ItemIsUserCheckable);
        cell->setCheckState(std::find(active.begin(), active.end(), c.id) != active.end() ? Qt::Checked : Qt::Unchecked);
    }
    auto *count = label({}, "status");
    root->addWidget(count);
    const auto chosen = [t] {
        std::vector<int> deck;
        for (int row = 0; row < t->rowCount(); ++row)
            if (t->item(row, 0)->checkState() == Qt::Checked) deck.push_back(t->item(row, 0)->data(Qt::UserRole).toInt());
        return deck;
    };
    auto *save = action("Save deck", this, [=] {
        guarded([&] { store_.setDeck(user_, chosen()); showHome("Deck saved."); });
    }, true);
    const auto update = [=] {
        const auto countSelected = chosen().size();
        count->setText(QString("%1 / %2 selected").arg(countSelected).arg(deckSize));
        save->setEnabled(countSelected == deckSize);
    };
    connect(t, &QTableWidget::itemChanged, this, update);
    root->addWidget(save, 0, Qt::AlignRight);
    update();
}

void Window::showHistory()
{
    auto *root = page("Match history", {}, [this] { showHome(); });
    auto *filters = new QHBoxLayout;
    auto *sort = new QComboBox;
    sort->addItems({"Date", "Result", "Opponent", "Opponent level"});
    auto *order = new QComboBox;
    order->addItems({"Descending", "Ascending"});
    filters->addWidget(label("Sort by"));
    filters->addWidget(sort);
    filters->addWidget(order);
    filters->addStretch();
    root->addLayout(filters);
    auto *t = table(root, {"Local time", "Result", "Opponent", "Level", "Mode", "XP", "Net coins"});
    auto *nav = new QHBoxLayout;
    auto *previous = new QPushButton("Previous");
    auto *next = new QPushButton("Next");
    auto *number = new QSpinBox;
    auto *pages = label({});
    nav->addStretch();
    nav->addWidget(previous);
    nav->addWidget(number);
    nav->addWidget(pages);
    nav->addWidget(next);
    root->addLayout(nav);
    const auto refresh = [=] {
        const auto history = store_.history(user_, sort->currentIndex(), order->currentIndex() == 0);
        const int total = std::max(1, (int(history.size()) + 9) / 10);
        const QSignalBlocker blocked(number);
        number->setRange(1, total);
        const int current = number->value();
        t->setRowCount(0);
        for (int i = (current - 1) * 10; i < std::min(int(history.size()), current * 10); ++i) {
            const auto &h = history[i];
            addRow(t, {QDateTime::fromString(h.date, Qt::ISODateWithMs).toLocalTime().toString("yyyy-MM-dd HH:mm"),
                h.result, h.opponent, QString::number(h.opponentLevel), h.mode, QString::number(h.xp), QString::number(h.coins)});
        }
        pages->setText(QString("of %1 · %2 matches").arg(total).arg(history.size()));
        previous->setEnabled(current > 1);
        next->setEnabled(current < total);
    };
    connect(number, &QSpinBox::valueChanged, this, refresh);
    for (auto *filter : {sort, order}) connect(filter, &QComboBox::currentIndexChanged, this, [=] {
        const QSignalBlocker blocked(number);
        number->setValue(1);
        refresh();
    });
    connect(previous, &QPushButton::clicked, number, [number] { number->stepDown(); });
    connect(next, &QPushButton::clicked, number, [number] { number->stepUp(); });
    refresh();
}

void Window::showProfile()
{
    const auto player = store_.player(user_);
    auto *root = page("Profile", {}, [this] { showHome(); });
    auto *box = panel(root);
    auto *f = formOn(box);
    auto *username = field(f, "Username", player.username);
    auto *nickname = field(f, "Nickname", player.nickname);
    auto *email = field(f, "Email", player.email);
    f->addRow("Recovery question", label(Store::questions().at(player.question)));
    box->addWidget(action("Save profile", this, [=] {
        guarded([&] {
            store_.editProfile(user_, username->text().trimmed(), nickname->text(), email->text().trimmed());
            notice_->setText("Profile saved.");
            notice_->show();
        });
    }, true));
    box->addWidget(action("Change password", this, [this] {
        QDialog dialog(this);
        auto *layout = dialogLayout(dialog, "Change password");
        auto *form = formOn(layout);
        auto *previous = field(form, "Current password", {}, true);
        auto *password = field(form, "New password", {}, true);
        auto *confirmation = field(form, "Confirm", {}, true);
        Captcha captcha = Captcha::generate();
        auto *challenge = label(captcha.question);
        auto *input = new QLineEdit;
        form->addRow(challenge, input);
        auto *error = label({}, "status");
        layout->addWidget(error);
        buttons(dialog, layout, "Save password", [&] {
            inDialog([&] {
                try { captcha.verify(input->text()); } catch (...) {
                    captcha = Captcha::generate();
                    challenge->setText(captcha.question);
                    input->clear();
                    throw;
                }
                store_.changePassword(user_, previous->text(), password->text(), confirmation->text(), captcha, input->text());
                dialog.accept();
            }, error);
        });
        if (dialog.exec() == QDialog::Accepted) {
            notice_->setText("Password changed.");
            notice_->show();
        }
    }));
    root->addStretch();
}

void Window::showSettings()
{
    auto *root = page("Settings", {}, [this] { showHome(); });
    auto *box = panel(root);
    auto *form = formOn(box);
    auto *theme = choice(form, "Theme", {"Night teal", "Amber plum"});
    auto *track = choice(form, "Soundtrack", {"Station pulse", "Signal drift"});
    theme->setCurrentIndex(settings_.value("theme", 0).toInt());
    track->setCurrentIndex(settings_.value("track", 0).toInt());
    const auto toggle = [&](const QString &title, const QString &key) {
        auto *check = new QCheckBox("Enabled");
        check->setChecked(settings_.value(key, true).toBool());
        form->addRow(title, check);
        connect(check, &QCheckBox::toggled, this, [=](bool enabled) {
            settings_.setValue(key, enabled);
            applySettings();
        });
    };
    const auto slider = [&](const QString &title, const QString &key, int initial) {
        auto *volume = new QSlider(Qt::Horizontal);
        volume->setRange(0, 100);
        volume->setValue(settings_.value(key, initial).toInt());
        form->addRow(title, volume);
        connect(volume, &QSlider::valueChanged, this, [=](int value) {
            settings_.setValue(key, value);
            applySettings();
        });
    };
    toggle("Music", "musicEnabled");
    slider("Music volume", "musicVolume", 25);
    toggle("Sound effects", "effectsEnabled");
    slider("Effect volume", "effectsVolume", 60);
    connect(theme, &QComboBox::currentIndexChanged, this, [this](int value) {
        settings_.setValue("theme", value);
        applySettings();
    });
    connect(track, &QComboBox::currentIndexChanged, this, [this](int value) {
        settings_.setValue("track", value);
        applySettings();
    });
    box->addWidget(action("Preview effect", this, [this] { audio_.hit(); }));
    root->addStretch();
}

void Window::showAdmin()
{
    auto *root = page("Catalogue administration", {}, [this] { showWelcome(); });
    auto *t = table(root, {"Card", "Faction", "Type", "Power", "Duration", "Damage", "Price"});
    t->setIconSize(QSize(32, 32));
    for (const auto &c : store_.catalog()) {
        addRow(t, {c.name, factions[c.faction], effectName(c.effect), QString::number(c.power), QString::number(c.length),
            QString::number(c.damage), QString::number(c.price)}, c.id);
        t->item(t->rowCount() - 1, 0)->setIcon(QIcon(cardArt(c)));
    }
    auto *tools = new QHBoxLayout;
    tools->addWidget(action("Add card", this, [this] { editCard(0); }, true));
    tools->addWidget(action("Edit selected", this, [this, t] { if (selectedCard(t)) editCard(selectedCard(t)); }));
    tools->addWidget(action("Delete selected", this, [this, t] {
        const int id = selectedCard(t);
        if (!id || QMessageBox::question(this, "Delete card", "Delete " + store_.card(id).name + "?") != QMessageBox::Yes) return;
        guarded([&] { store_.removeCard(user_, id); showAdmin(); });
    }));
    tools->addStretch();
    tools->addWidget(action("View players", this, [this] {
        auto *root = page("Players", {}, [this] { showAdmin(); });
        auto *list = table(root, {"Username", "Nickname", "Level", "Coins"});
        for (const auto &player : store_.players())
            addRow(list, {player.username, player.nickname, QString::number(player.level), QString::number(player.coins)});
    }));
    tools->addWidget(action("Log out", this, [this] { showWelcome(); }));
    root->addLayout(tools);
}

void Window::editCard(int id)
{
    Card c = id ? store_.card(id) : Card{};
    QDialog dialog(this);
    auto *layout = dialogLayout(dialog, id ? "Edit card" : "Add attack card");
    auto *form = formOn(layout);
    auto *name = field(form, "Name", c.name);
    auto *faction = choice(form, "Faction", factionNames());
    faction->setCurrentIndex(c.faction);
    auto *power = integer(form, "Attack / defense", 0, 101, c.power);
    auto *duration = integer(form, "Duration", 1, 5, c.length);
    auto *damage = integer(form, "Damage / heal", 0, 50, c.damage);
    power->setEnabled(c.effect == Effect::Strike);
    duration->setEnabled(occupiesLane(c.effect));
    damage->setEnabled(c.effect == Effect::Strike || c.effect == Effect::Heal);
    auto *price = integer(form, "Price", 1, 100000, c.price);
    auto *unlock = integer(form, "Player level for upgrade", 1, 100, c.unlock);
    auto *upgrade = integer(form, "Base upgrade cost", 1, 100000, c.upgrade);
    auto *art = choice(form, "Artwork", {"Portrait 1", "Portrait 2", "Portrait 3", "Portrait 4", "Portrait 5", "Portrait 6"});
    art->setCurrentIndex(c.art);
    auto *preview = new QLabel;
    layout->addWidget(preview, 0, Qt::AlignHCenter);
    const auto update = [=] {
        Card candidate = c;
        candidate.art = art->currentIndex();
        candidate.faction = faction->currentIndex();
        preview->setPixmap(portrait(cardArt(candidate), QSize(96, 96), factionColor(candidate.faction)));
    };
    connect(faction, &QComboBox::currentIndexChanged, preview, update);
    connect(art, &QComboBox::currentIndexChanged, preview, update);
    update();
    auto *error = label({}, "status");
    layout->addWidget(error);
    buttons(dialog, layout, "Save card", [&, this] {
        inDialog([&] {
            c.name = name->text();
            c.faction = faction->currentIndex();
            c.power = power->value();
            c.length = duration->value();
            c.damage = damage->value();
            c.price = price->value();
            c.unlock = unlock->value();
            c.upgrade = upgrade->value();
            c.art = art->currentIndex();
            store_.saveCard(user_, c);
            dialog.accept();
        }, error);
    });
    if (dialog.exec() == QDialog::Accepted) showAdmin();
}

void Window::beginMatch(const QString &opponent, int firstFaction, int secondFaction, int amount, int stage)
{
    auto a = store_.fighter(user_, firstFaction, false);
    auto b = stage > 0 ? Store::computer(stage) : store_.fighter(opponent, secondFaction, false);
    auto game = std::make_unique<Match>(std::move(a), std::move(b), stage == 5);
    const QString ticket = amount ? store_.reserveWager(user_, opponent, amount) : QString();
    match_ = std::move(game);
    stage_ = stage;
    strikeTick_ = 0;
    opponent_ = opponent;
    ticket_ = ticket;
    mode_ = stage > 0 ? "Solo campaign" : amount ? "Coin wager" : "Local duel";
    auto *old = takeCentralWidget();
    if (old) { old->hide(); old->deleteLater(); }
    notice_ = nullptr;
    arena_ = new Arena(*match_, [this] { guarded([this] { placementComplete(); }); },
                       [this] { guarded([this] { leaveMatch(); }); });
    arena_->strike = [this](int value) { guarded([&] {
        match_->resolveStrike(value);
        audio_.hit();
        afterMove();
    }); };
    setCentralWidget(arena_);
    arena_->setFocus();
    afterMove();
}

void Window::placementComplete()
{
    if (match_->lastPlay()) audio_.playCard(*match_->lastPlay());
    afterMove();
}

void Window::afterMove()
{
    switch (match_->phase()) {
    case Phase::Placement:
        arena_->render();
        if (match_->side(match_->turn()).fighter.computer) clock_.start(440);
        else clock_.stop();
        break;
    case Phase::Timeline:
        arena_->render();
        clock_.start(125);
        break;
    case Phase::Strike:
        strikeTick_ = 0;
        arena_->render();
        arena_->meter(match_->strikeValue(0));
        clock_.start(46);
        break;
    case Phase::Finished:
        clock_.stop();
        settle();
        break;
    }
}

void Window::tick()
{
    const auto previous = match_->phase();
    if (previous == Phase::Placement) {
        match_->computerMove();
        placementComplete();
    } else if (previous == Phase::Timeline) {
        match_->stepTimeline();
        if (match_->phase() == previous) arena_->render(false);
        else afterMove();
    } else if (previous == Phase::Strike) {
        const int value = match_->strikeValue(++strikeTick_);
        arena_->meter(value);
        const auto &striker = match_->side(match_->strikePlayer());
        if (strikeTick_ >= 75 || (striker.fighter.computer && strikeTick_ >= 10 && value >= 67 && value <= 86)) {
            match_->resolveStrike(strikeTick_ >= 75 ? 0 : value);
            afterMove();
        }
    }
}

void Window::settle()
{
    const auto winner = match_->winner();
    MatchReceipt result;
    try {
        result = store_.settle(*match_, user_, opponent_, mode_, ticket_, stage_);
    } catch (const std::exception &error) {
        arena_->render();
        const auto answer = QMessageBox::warning(this, "Could not save result", QString::fromUtf8(error.what()),
                                                 QMessageBox::Retry | QMessageBox::Cancel);
        if (answer == QMessageBox::Retry) QTimer::singleShot(0, this, [this] { settle(); });
        return;
    }
    ticket_.clear();
    const auto first = store_.player(user_);
    const QString secondSummary = opponent_.isEmpty() ? QString() : receiptText(store_.player(opponent_), result.reward[1]);
    const bool campaign = stage_ > 0;
    const QString outcome = winner == -1 ? "Draw" : campaign ? (winner == 0 ? "Victory" : "Defeat") :
                                match_->side(winner).fighter.name + " wins";
    const QString totals = QString("Final HP  %1 / %2").arg(match_->side(0).hp).arg(match_->side(1).hp);
    arena_ = nullptr;
    auto *root = page(outcome, totals);
    match_.reset();
    auto *box = panel(root);
    box->addWidget(label(receiptText(first, result.reward[0])));
    if (!secondSummary.isEmpty()) box->addWidget(label(secondSummary));
    if (campaign) box->addWidget(label(first.stage == 6 ? "Campaign completed." : winner == 0 ?
        "Next stage unlocked." : "Campaign reset to stage 1.", "status"));
    box->addWidget(action(campaign ? "Back to campaign map" : "Back to main menu", this, [this, campaign] {
        if (campaign) showCampaign(); else showHome();
    }, true));
    audio_.hit();
    root->addStretch();
}

void Window::leaveMatch()
{
    const int interval = clock_.isActive() ? clock_.interval() : -1;
    clock_.stop();
    const auto answer = QMessageBox::question(this, "Exit match", "Leave this battle? A reserved stake will be refunded.");
    if (answer != QMessageBox::Yes) {
        if (interval > 0) clock_.start(interval);
        return;
    }
    try {
        store_.refundWager(ticket_);
    } catch (...) {
        if (interval > 0) clock_.start(interval);
        throw;
    }
    ticket_.clear();
    arena_ = nullptr;
    if (stage_) showCampaign();
    else showHome("Battle closed.");
    match_.reset();
}
}

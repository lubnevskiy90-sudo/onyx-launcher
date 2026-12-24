#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QFrame>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTime>
#include <QTimer>
#include <QProcess>
#include <QSettings>
#include <QStackedWidget>
#include <QListWidget>
#include <QProgressBar>

class BookCard : public QFrame {
    Q_OBJECT
public:
    BookCard(const QString &path, const QString &title, int progress, QWidget *parent = 0)
        : QFrame(parent), m_path(path) {
        setFixedSize(170, 225);
        setStyleSheet(
            "BookCard { background: #FFFFFF; border: 1px solid #000000; }"
            "QLabel { border: none; background: transparent; color: #000000; }"
        );

        QVBoxLayout *lay = new QVBoxLayout(this);
        lay->setContentsMargins(8, 8, 8, 8);
        lay->setSpacing(6);

        // Заглушка обложки (максимально быстрая для E-Ink)
        QLabel *cover = new QLabel(title.left(2).toUpper());
        cover->setAlignment(Qt::AlignCenter);
        cover->setFixedHeight(130);
        cover->setStyleSheet(
            "background: #E0E0E0; border: 1px solid #000000; "
            "font-size: 36px; font-weight: bold;"
        );
        lay->addWidget(cover);

        QLabel *lblTitle = new QLabel(title);
        lblTitle->setWordWrap(true);
        lblTitle->setStyleSheet("font-size: 14px; font-weight: bold;");
        lblTitle->setMaximumHeight(40);
        lay->addWidget(lblTitle);

        QHBoxLayout *progLay = new QHBoxLayout();
        progLay->setSpacing(6);
        QProgressBar *bar = new QProgressBar();
        bar->setRange(0, 100);
        bar->setValue(progress);
        bar->setTextVisible(false);
        bar->setFixedHeight(6);
        bar->setStyleSheet(
            "QProgressBar { border: 1px solid #000000; background: #FFFFFF; }"
            "QProgressBar::chunk { background: #000000; }"
        );
        QLabel *lblPct = new QLabel(progress > 0 ? QString("%1%").arg(progress) : "новое");
        lblPct->setStyleSheet("font-size: 12px;");
        progLay->addWidget(bar, 1);
        progLay->addWidget(lblPct);
        lay->addLayout(progLay);
    }

signals:
    void clicked(const QString &path);

protected:
    void mouseReleaseEvent(QMouseEvent *) {
        emit clicked(m_path);
    }

private:
    QString m_path;
};

class OnyxModernLauncher : public QWidget {
    Q_OBJECT
public:
    OnyxModernLauncher(QWidget *parent = 0) : QWidget(parent) {
        setFixedSize(600, 800);
        m_booksDir = "/media/flash/Books";
        m_settings = new QSettings("/media/flash/.onyx_launcher.ini", QSettings::IniFormat, this);

        setStyleSheet(
            "QWidget { background: #FFFFFF; color: #000000; font-family: 'Liberation Sans', sans-serif; }"
            "QLineEdit { border: 1px solid #000000; padding: 8px 12px; font-size: 16px; background: #FFFFFF; }"
            "QPushButton { background: #FFFFFF; border: 1px solid #000000; padding: 8px 16px; font-size: 15px; font-weight: bold; }"
            "QPushButton:pressed { background: #000000; color: #FFFFFF; }"
            "QListWidget { border: 1px solid #000000; font-size: 18px; outline: 0; }"
            "QListWidget::item { padding: 12px; border-bottom: 1px solid #CCCCCC; }"
            "QListWidget::item:selected { background: #000000; color: #FFFFFF; }"
        );

        QVBoxLayout *root = new QVBoxLayout(this);
        root->setContentsMargins(18, 12, 18, 10);
        root->setSpacing(12);

        // --- Верхняя панель (Время + Батарея) ---
        QHBoxLayout *topBar = new QHBoxLayout();
        m_timeLabel = new QLabel();
        m_timeLabel->setStyleSheet("font-size: 18px; font-weight: bold;");
        m_batLabel = new QLabel();
        m_batLabel->setStyleSheet("font-size: 16px;");
        topBar->addWidget(m_timeLabel);
        topBar->addStretch();
        topBar->addWidget(m_batLabel);
        root->addLayout(topBar);

        // --- Поиск ---
        m_search = new QLineEdit();
        m_search->setPlaceholderText("Поиск по книгам и авторам...");
        connect(m_search, SIGNAL(textChanged(QString)), this, SLOT(filterBooks(QString)));
        root->addWidget(m_search);

        // --- Стек страниц ---
        m_stack = new QStackedWidget();
        m_stack->addWidget(buildHomePage());
        m_stack->addWidget(buildFilesPage());
        m_stack->addWidget(buildSettingsPage());
        root->addWidget(m_stack, 1);

        // --- Строка статистики ---
        QLabel *stats = new QLabel(
            QString("Сегодня: %1 мин чтения  •  Книг на полке: %2")
                .arg(m_settings->value("reading_minutes", 0).toInt())
                .arg(m_allBooks.size())
        );
        stats->setAlignment(Qt::AlignCenter);
        stats->setStyleSheet("border: 1px solid #000000; padding: 6px; font-size: 14px;");
        root->addWidget(stats);

        // --- Нижняя панель навигации ---
        QHBoxLayout *nav = new QHBoxLayout();
        nav->setSpacing(8);
        QPushButton *btnLib = new QPushButton("Библиотека");
        QPushButton *btnNotes = new QPushButton("Заметки");
        QPushButton *btnFiles = new QPushButton("Файлы");
        QPushButton *btnSet = new QPushButton("Настройки");

        connect(btnLib, SIGNAL(clicked()), this, SLOT(showHome()));
        connect(btnNotes, SIGNAL(clicked()), this, SLOT(showFiles()));
        connect(btnFiles, SIGNAL(clicked()), this, SLOT(showFiles()));
        connect(btnSet, SIGNAL(clicked()), this, SLOT(showSettings()));

        nav->addWidget(btnLib);
        nav->addWidget(btnNotes);
        nav->addWidget(btnFiles);
        nav->addWidget(btnSet);
        root->addLayout(nav);

        // Обновление часов и заряда раз в минуту
        QTimer *timer = new QTimer(this);
        connect(timer, SIGNAL(timeout()), this, SLOT(updateStatus()));
        timer->start(60000);
        updateStatus();
    }

private slots:
    void updateStatus() {
        m_timeLabel->setText(QTime::currentTime().toString("hh:mm"));
        m_batLabel->setText(QString("Батарея: %1%").arg(readBattery()));
    }

    void openBook(const QString &path) {
        if (path.isEmpty() || !QFile::exists(path)) return;
        m_settings->setValue("last_book", path);
        m_settings->sync();
        QProcess::startDetached("/usr/bin/cr3", QStringList() << path);
    }

    void openLastBook() {
        openBook(m_settings->value("last_book").toString());
    }

    void openFromList(QListWidgetItem *item) {
        openBook(m_booksDir + "/" + item->text());
    }

    void filterBooks(const QString &query) {
        Q_UNUSED(query);
        rebuildShelf(query);
    }

    void showHome()     { m_stack->setCurrentIndex(0); }
    void showFiles()    { m_stack->setCurrentIndex(1); }
    void showSettings() { m_stack->setCurrentIndex(2); }

    void goToSleep() {
        system("echo mem > /sys/power/state");
    }

    void exitToStock() {
        qApp->quit();
    }

private:
    QString m_booksDir;
    QSettings *m_settings;
    QLabel *m_timeLabel;
    QLabel *m_batLabel;
    QLineEdit *m_search;
    QStackedWidget *m_stack;
    QGridLayout *m_shelfGrid;
    QLabel *m_lastTitle;
    QListWidget *m_fileList;
    QStringList m_allBooks;

    QString readBattery() {
        QFile f("/sys/class/power_supply/mc13892_bat/capacity");
        if (f.open(QIODevice::ReadOnly | QIODevice::Text))
            return QString(f.readAll()).trimmed();
        return "--";
    }

    void scanBooks() {
        QDir dir(m_booksDir);
        QStringList filters;
        filters << "*.fb2" << "*.epub" << "*.pdf" << "*.txt" << "*.zip" << "*.mobi";
        dir.setNameFilters(filters);
        m_allBooks = dir.entryList(QDir::Files, QDir::Name);
    }

    QWidget* buildHomePage() {
        scanBooks();
        QWidget *page = new QWidget();
        QVBoxLayout *lay = new QVBoxLayout(page);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(14);

        // --- Карточка "Сейчас читаю" ---
        QFrame *current = new QFrame();
        current->setStyleSheet("QFrame { border: 1px solid #000000; background: #FFFFFF; } QLabel { border: none; }");
        QHBoxLayout *curLay = new QHBoxLayout(current);
        curLay->setContentsMargins(14, 14, 14, 14);
        curLay->setSpacing(14);

        QLabel *curCover = new QLabel("BK");
        curCover->setFixedSize(95, 130);
        curCover->setAlignment(Qt::AlignCenter);
        curCover->setStyleSheet("background: #E0E0E0; border: 1px solid #000000; font-size: 28px; font-weight: bold;");
        curLay->addWidget(curCover);

        QVBoxLayout *info = new QVBoxLayout();
        QLabel *lblHeader = new QLabel("Сейчас читаю");
        lblHeader->setStyleSheet("font-size: 13px;");
        QString lastPath = m_settings->value("last_book").toString();
        m_lastTitle = new QLabel(lastPath.isEmpty() ? "Выберите книгу ниже" : QFileInfo(lastPath).completeBaseName());
        m_lastTitle->setWordWrap(true);
        m_lastTitle->setStyleSheet("font-size: 22px; font-weight: bold;");

        QProgressBar *curBar = new QProgressBar();
        curBar->setRange(0, 100);
        curBar->setValue(lastPath.isEmpty() ? 0 : 15);
        curBar->setTextVisible(false);
        curBar->setFixedHeight(8);
        curBar->setStyleSheet(
            "QProgressBar { border: 1px solid #000000; background: #FFFFFF; }"
            "QProgressBar::chunk { background: #000000; }"
        );

        QPushButton *btnCont = new QPushButton("Продолжить");
        btnCont->setFixedWidth(150);
        connect(btnCont, SIGNAL(clicked()), this, SLOT(openLastBook()));

        info->addWidget(lblHeader);
        info->addWidget(m_lastTitle);
        info->addWidget(curBar);
        info->addWidget(btnCont);
        curLay->addLayout(info, 1);
        lay->addWidget(current);

        // --- Заголовок полки ---
        QLabel *shelfTitle = new QLabel("Моя полка");
        shelfTitle->setStyleSheet("font-size: 22px; font-weight: bold;");
        lay->addWidget(shelfTitle);

        // --- Сетка книг (3 в ряд) ---
        QWidget *shelfBox = new QWidget();
        m_shelfGrid = new QGridLayout(shelfBox);
        m_shelfGrid->setContentsMargins(0, 0, 0, 0);
        m_shelfGrid->setSpacing(12);
        lay->addWidget(shelfBox);
        lay->addStretch();

        rebuildShelf("");
        return page;
    }

    void rebuildShelf(const QString &filter) {
        while (QLayoutItem *item = m_shelfGrid->takeAt(0)) {
            if (item->widget()) item->widget()->deleteLater();
            delete item;
        }
        int shown = 0;
        for (int i = 0; i < m_allBooks.size() && shown < 3; ++i) {
            const QString &name = m_allBooks[i];
            if (!filter.isEmpty() && !name.contains(filter, Qt::CaseInsensitive))
                continue;
            QString full = m_booksDir + "/" + name;
            BookCard *card = new BookCard(full, QFileInfo(name).completeBaseName(), 0);
            connect(card, SIGNAL(clicked(QString)), this, SLOT(openBook(QString)));
            m_shelfGrid->addWidget(card, 0, shown);
            shown++;
        }
        if (shown == 0) {
            QLabel *empty = new QLabel("Книги не найдены в /media/flash/Books");
            empty->setStyleSheet("font-size: 16px;");
            m_shelfGrid->addWidget(empty, 0, 0);
        }
    }

    QWidget* buildFilesPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *lay = new QVBoxLayout(page);
        lay->setContentsMargins(0, 0, 0, 0);
        m_fileList = new QListWidget();
        m_fileList->addItems(m_allBooks);
        connect(m_fileList, SIGNAL(itemClicked(QListWidgetItem*)), this, SLOT(openFromList(QListWidgetItem*)));
        lay->addWidget(m_fileList);
        return page;
    }

    QWidget* buildSettingsPage() {
        QWidget *page = new QWidget();
        QVBoxLayout *lay = new QVBoxLayout(page);
        lay->setContentsMargins(0, 10, 0, 0);
        lay->setSpacing(12);

        QPushButton *btnSleep = new QPushButton("Режим сна");
        QPushButton *btnExit = new QPushButton("Выйти в родную оболочку");
        connect(btnSleep, SIGNAL(clicked()), this, SLOT(goToSleep()));
        connect(btnExit, SIGNAL(clicked()), this, SLOT(exitToStock()));

        lay->addWidget(btnSleep);
        lay->addWidget(btnExit);
        lay->addStretch();
        return page;
    }
};

#include "main.moc"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    OnyxModernLauncher w;
    w.showFullScreen();
    return app.exec();
}

#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QHeaderView>
#include <QMessageBox>
#include <QRegularExpression>
#include <QColor>
#include <QBrush>
#include <QSaveFile>
#include <QAbstractItemModel>

using namespace Qt;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    setWindowTitle("LogAnalyzer");
    resize(1100, 650);

    // Настройка таблицы
    ui->logTable->setColumnCount(3);

    ui->logTable->setHorizontalHeaderLabels(
        {"Время", "Уровень", "Сообщение"});

    ui->logTable->horizontalHeader()
        ->setDefaultAlignment(AlignLeft | AlignVCenter);

    ui->logTable->horizontalHeader()
        ->setSectionResizeMode(
            0, QHeaderView::ResizeToContents);

    ui->logTable->horizontalHeader()
        ->setSectionResizeMode(
            1, QHeaderView::ResizeToContents);

    ui->logTable->horizontalHeader()
        ->setStretchLastSection(true);

    ui->logTable->setEditTriggers(
        QAbstractItemView::NoEditTriggers);

    ui->logTable->setSelectionBehavior(
        QAbstractItemView::SelectRows);

    ui->logTable->setAlternatingRowColors(true);
    ui->logTable->setWordWrap(false);

    // Сортировка по заголовкам
    ui->logTable->setSortingEnabled(true);
    ui->logTable->sortItems(0, AscendingOrder);

    // Настройка фильтра
    ui->levelComboBox->clear();

    ui->levelComboBox->addItems(
        {"Все уровни", "INFO", "WARNING",
         "ERROR", "DEBUG", "UNKNOWN"});

    // Настройка поиска
    ui->searchEdit->clear();

    ui->searchEdit->setPlaceholderText(
        "Поиск по логам...");

    ui->searchEdit->setClearButtonEnabled(true);

    // Начальные значения
    ui->fileLabel->setText("Файл не выбран");
    ui->infoLabel->setText("INFO: 0");
    ui->warningLabel->setText("WARNING: 0");
    ui->errorLabel->setText("ERROR: 0");

    ui->infoLabel->setStyleSheet(
        "color: green; font-weight: bold;");

    ui->warningLabel->setStyleSheet(
        "color: darkorange; font-weight: bold;");

    ui->errorLabel->setStyleSheet(
        "color: red; font-weight: bold;");

    ui->exportButton->setEnabled(false);

    // Подключение сигналов
    connect(ui->openButton,
            &QPushButton::clicked,
            this,
            &MainWindow::openFile);

    connect(ui->exportButton,
            &QPushButton::clicked,
            this,
            &MainWindow::exportFile);

    connect(ui->searchEdit,
            &QLineEdit::textChanged,
            this,
            &MainWindow::applyFilters);

    connect(ui->levelComboBox,
            &QComboBox::currentTextChanged,
            this,
            &MainWindow::applyFilters);

    connect(ui->logTable->model(),
            &QAbstractItemModel::layoutChanged,
            this,
            &MainWindow::applyFilters,
            QueuedConnection);

    statusBar()->showMessage("Готово");
}

MainWindow::~MainWindow()
{
    delete ui;
}

// Открытие и чтение файла
void MainWindow::openFile()
{
    QString fileName = QFileDialog::getOpenFileName(
        this,
        "Открыть файл логов",
        "",
        "Log files (*.log *.txt);;All files (*)");

    if (fileName.isEmpty())
        return;

    QFile file(fileName);

    if (!file.open(QIODevice::ReadOnly |
                   QIODevice::Text))
    {
        QMessageBox::critical(
            this, "Ошибка", file.errorString());
        return;
    }

    ui->fileLabel->setText(fileName);

    ui->searchEdit->clear();
    ui->levelComboBox->setCurrentIndex(0);

    // Отключаем сортировку при заполнении
    ui->logTable->setSortingEnabled(false);
    ui->logTable->setUpdatesEnabled(false);
    ui->logTable->setRowCount(0);

    int info = 0;
    int warning = 0;
    int error = 0;

    QTextStream in(&file);
    in.setCodec("UTF-8");

    QRegularExpression regex(
        R"(^(.+?)\s+\[?(INFO|WARNING|ERROR|DEBUG)\]?\s+(.*)$)",
        QRegularExpression::CaseInsensitiveOption);

    while (!in.atEnd())
    {
        QString line = in.readLine();

        auto match = regex.match(line);

        QString time;
        QString level = "UNKNOWN";
        QString message = line;

        if (match.hasMatch())
        {
            time = match.captured(1);
            level = match.captured(2).toUpper();
            message = match.captured(3);
        }

        int row = ui->logTable->rowCount();

        ui->logTable->insertRow(row);

        auto *timeItem =
            new QTableWidgetItem(time);

        auto *levelItem =
            new QTableWidgetItem(level);

        auto *messageItem =
            new QTableWidgetItem(message);

        // Полное сообщение при наведении
        messageItem->setToolTip(message);
        timeItem->setToolTip(time);

        // Цветовое выделение уровней
        if (level == "INFO")
        {
            info++;
            levelItem->setForeground(
                QBrush(QColor("green")));
        }
        else if (level == "WARNING")
        {
            warning++;
            levelItem->setForeground(
                QBrush(QColor("darkorange")));
        }
        else if (level == "ERROR")
        {
            error++;
            levelItem->setForeground(
                QBrush(QColor("red")));
        }
        else if (level == "DEBUG")
        {
            levelItem->setForeground(
                QBrush(QColor("blue")));
        }

        ui->logTable->setItem(row, 0, timeItem);
        ui->logTable->setItem(row, 1, levelItem);
        ui->logTable->setItem(row, 2, messageItem);
    }

    // Обновление статистики
    ui->infoLabel->setText(
        QString("INFO: %1").arg(info));

    ui->warningLabel->setText(
        QString("WARNING: %1").arg(warning));

    ui->errorLabel->setText(
        QString("ERROR: %1").arg(error));

    file.close();

    // Возвращаем сортировку
    ui->logTable->setSortingEnabled(true);
    ui->logTable->setUpdatesEnabled(true);

    applyFilters();
}

// Поиск и фильтрация
void MainWindow::applyFilters()
{
    QString search =
        ui->searchEdit->text().trimmed();

    QString level =
        ui->levelComboBox->currentText();

    int visibleRows = 0;

    for (int row = 0;
         row < ui->logTable->rowCount(); row++)
    {
        auto *timeItem =
            ui->logTable->item(row, 0);

        auto *levelItem =
            ui->logTable->item(row, 1);

        auto *messageItem =
            ui->logTable->item(row, 2);

        if (!timeItem || !levelItem || !messageItem)
            continue;

        QString time = timeItem->text();
        QString rowLevel = levelItem->text();
        QString message = messageItem->text();

        bool matchesLevel =
            level == "Все уровни" ||
            rowLevel == level;

        bool matchesSearch =
            time.contains(search, CaseInsensitive) ||
            rowLevel.contains(search, CaseInsensitive) ||
            message.contains(search, CaseInsensitive);

        bool visible =
            matchesLevel && matchesSearch;

        ui->logTable->setRowHidden(
            row, !visible);

        if (visible)
            visibleRows++;
    }

    ui->exportButton->setEnabled(visibleRows > 0);

    statusBar()->showMessage(
        QString("Показано %1 из %2 записей")
            .arg(visibleRows)
            .arg(ui->logTable->rowCount()));
}

// Экспорт отфильтрованных записей
void MainWindow::exportFile()
{
    QString fileName = QFileDialog::getSaveFileName(
        this,
        "Экспорт логов",
        "filtered.log",
        "Log files (*.log);;Text files (*.txt)");

    if (fileName.isEmpty())
        return;

    if (!fileName.endsWith(".log", CaseInsensitive) &&
        !fileName.endsWith(".txt", CaseInsensitive))
    {
        fileName += ".log";
    }

    QSaveFile file(fileName);

    if (!file.open(QIODevice::WriteOnly |
                   QIODevice::Text))
    {
        QMessageBox::critical(
            this, "Ошибка", file.errorString());
        return;
    }

    QTextStream out(&file);
    out.setCodec("UTF-8");

    int exported = 0;

    for (int row = 0;
         row < ui->logTable->rowCount(); row++)
    {
        if (ui->logTable->isRowHidden(row))
            continue;

        QString time =
            ui->logTable->item(row, 0)->text();

        QString level =
            ui->logTable->item(row, 1)->text();

        QString message =
            ui->logTable->item(row, 2)->text();

        if (level == "UNKNOWN" && time.isEmpty())
        {
            out << message << "\n";
        }
        else
        {
            out << time << " "
                << level << " "
                << message << "\n";
        }

        exported++;
    }

    out.flush();

    if (out.status() != QTextStream::Ok ||
        !file.commit())
    {
        QMessageBox::critical(
            this,
            "Ошибка",
            "Не удалось сохранить файл");
        return;
    }

    QMessageBox::information(
        this,
        "Экспорт завершён",
        QString("Сохранено записей: %1").arg(exported));
}

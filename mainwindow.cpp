#include "mainwindow.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlTableModel>
#include <QStringList>
#include <QTableView>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
    QString error;
    if (!m_database.open(&error)) {
        showError(error);
        return;
    }
    m_pathLabel->setText(QStringLiteral("Файл базы данных: %1").arg(m_database.path()));
    if (!m_database.ensureSchema(&error)) {
        showError(error);
        return;
    }
    if (!m_database.seedIfEmpty(&error))
        log(QStringLiteral("[SEED] Начальные записи не добавлены: %1").arg(error));

    m_model = new QSqlTableModel(this, m_database.connection());
    m_model->setTable(QStringLiteral("contacts"));
    m_model->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_model->setHeaderData(0, Qt::Horizontal, QStringLiteral("Код"));
    m_model->setHeaderData(1, Qt::Horizontal, QStringLiteral("Имя"));
    m_model->setHeaderData(2, Qt::Horizontal, QStringLiteral("Телефон"));
    m_model->setHeaderData(3, Qt::Horizontal, QStringLiteral("Электронная почта"));
    m_model->setHeaderData(4, Qt::Horizontal, QStringLiteral("Группа"));
    m_model->setSort(1, Qt::AscendingOrder);
    if (!m_model->select())
        showError(QStringLiteral("Не удалось прочитать таблицу: %1").arg(m_model->lastError().text()));

    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setSortingEnabled(true);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnHidden(0, true);
    refreshGroups();
    refreshStatus();
    log(QStringLiteral("[INIT] Телефонная книга готова. Записей: %1").arg(m_database.contactCount()));
}

MainWindow::~MainWindow()
{
    if (m_table)
        m_table->setModel(nullptr);
    delete m_model;
    m_model = nullptr;
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Телефонная книга — Qt SQL / SQLite"));
    resize(960, 680);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    m_pathLabel = new QLabel(this);
    m_pathLabel->setWordWrap(true);
    root->addWidget(m_pathLabel);

    auto *filterRow = new QHBoxLayout;
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(QStringLiteral("Поиск по имени…"));
    m_group = new QComboBox(this);
    m_group->setMinimumWidth(170);
    filterRow->addWidget(m_search, 1);
    filterRow->addWidget(new QLabel(QStringLiteral("Группа:"), this));
    filterRow->addWidget(m_group);
    root->addLayout(filterRow);

    m_table = new QTableView(this);
    root->addWidget(m_table, 1);

    auto *buttons = new QGridLayout;
    const QStringList names = {
        QStringLiteral("Добавить контакт"), QStringLiteral("Удалить выделенные"),
        QStringLiteral("Сохранить правки"), QStringLiteral("Отменить правки"),
        QStringLiteral("Обновить"), QStringLiteral("Пакетная вставка"),
        QStringLiteral("Тест отката"), QStringLiteral("Тест ошибки схемы")
    };
    QList<QPushButton *> controls;
    for (const QString &name : names)
        controls.append(new QPushButton(name, this));
    for (int i = 0; i < controls.size(); ++i)
        buttons->addWidget(controls.at(i), i / 4, i % 4);
    root->addLayout(buttons);

    m_status = new QLabel(this);
    root->addWidget(m_status);
    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setMaximumHeight(150);
    root->addWidget(m_log);

    connect(m_search, &QLineEdit::textChanged, this, &MainWindow::applyFilter);
    connect(m_group, &QComboBox::currentTextChanged, this, &MainWindow::applyFilter);
    connect(controls[0], &QPushButton::clicked, this, &MainWindow::addContact);
    connect(controls[1], &QPushButton::clicked, this, &MainWindow::removeSelected);
    connect(controls[2], &QPushButton::clicked, this, &MainWindow::saveChanges);
    connect(controls[3], &QPushButton::clicked, this, &MainWindow::revertChanges);
    connect(controls[4], &QPushButton::clicked, this, &MainWindow::refresh);
    connect(controls[5], &QPushButton::clicked, this, &MainWindow::bulkInsertDemo);
    connect(controls[6], &QPushButton::clicked, this, &MainWindow::rollbackDemo);
    connect(controls[7], &QPushButton::clicked, this, &MainWindow::missingTableDemo);
}

void MainWindow::log(const QString &message)
{
    m_log->appendPlainText(message);
}

void MainWindow::showError(const QString &message)
{
    log(QStringLiteral("[ERROR] %1").arg(message));
    QMessageBox::warning(this, QStringLiteral("Ошибка"), message);
}

bool MainWindow::modelReady() const
{
    if (m_model)
        return true;
    QMessageBox::warning(nullptr, QStringLiteral("База недоступна"), QStringLiteral("Модель таблицы не создана."));
    return false;
}

void MainWindow::refreshGroups()
{
    if (!m_database.connection().isOpen())
        return;
    const QString previous = m_group->currentText();
    const QSignalBlocker blocker(m_group);
    m_group->clear();
    m_group->addItem(QStringLiteral("Все группы"));
    QSqlQuery query(m_database.connection());
    if (query.exec(QStringLiteral("SELECT DISTINCT grp FROM contacts ORDER BY grp"))) {
        while (query.next())
            m_group->addItem(query.value(0).toString());
    }
    const int index = m_group->findText(previous);
    m_group->setCurrentIndex(index >= 0 ? index : 0);
}

void MainWindow::refreshStatus()
{
    const int total = m_database.contactCount();
    const int shown = m_model ? m_model->rowCount() : 0;
    const bool dirty = m_model && m_model->isDirty();
    m_status->setText(QStringLiteral("Всего записей: %1 | Отображается: %2 | Несохранённые изменения: %3")
                       .arg(total).arg(shown).arg(dirty ? QStringLiteral("есть") : QStringLiteral("нет")));
}

void MainWindow::applyFilter()
{
    if (!modelReady())
        return;
    QStringList conditions;
    const QString text = m_search->text().trimmed();
    if (!text.isEmpty()) {
        QString safe = text;
        safe.replace(QLatin1Char('\''), QStringLiteral("''"));
        conditions << QStringLiteral("name LIKE '%%1%'").arg(safe);
    }
    const QString group = m_group->currentText();
    if (!group.isEmpty() && group != QStringLiteral("Все группы")) {
        QString safe = group;
        safe.replace(QLatin1Char('\''), QStringLiteral("''"));
        conditions << QStringLiteral("grp = '%1'").arg(safe);
    }
    const QString filter = conditions.join(QStringLiteral(" AND "));
    m_model->setFilter(filter);
    if (!m_model->select())
        log(QStringLiteral("[FILTER ERROR] %1").arg(m_model->lastError().text()));
    log(QStringLiteral("[FILTER] %1").arg(filter.isEmpty() ? QStringLiteral("снят") : filter));
    refreshStatus();
}

void MainWindow::addContact()
{
    if (!modelReady())
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Новый контакт"));
    auto *form = new QFormLayout(&dialog);
    auto *name = new QLineEdit(&dialog);
    auto *phone = new QLineEdit(&dialog);
    auto *email = new QLineEdit(&dialog);
    auto *group = new QLineEdit(QStringLiteral("Общие"), &dialog);
    form->addRow(QStringLiteral("Имя:"), name);
    form->addRow(QStringLiteral("Телефон:"), phone);
    form->addRow(QStringLiteral("Почта:"), email);
    form->addRow(QStringLiteral("Группа:"), group);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    form->addRow(box);
    connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return;

    if (m_model->isDirty() && !m_model->submitAll()) {
        showError(QStringLiteral("Сначала не удалось сохранить изменения в таблице: %1").arg(m_model->lastError().text()));
        return;
    }

    const QString contactName = name->text().trimmed();
    const QString contactPhone = phone->text().trimmed();
    if (contactName.isEmpty() || contactPhone.isEmpty()) {
        showError(QStringLiteral("Имя и телефон обязательны."));
        return;
    }
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("INSERT INTO contacts(name, phone, email, grp) VALUES(?, ?, ?, ?)"));
    query.bindValue(0, contactName);
    query.bindValue(1, contactPhone);
    query.bindValue(2, email->text().trimmed());
    query.bindValue(3, group->text().trimmed().isEmpty() ? QStringLiteral("Общие") : group->text().trimmed());
    if (!query.exec()) {
        const QString details = query.lastError().text();
        if (details.contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive))
            showError(QStringLiteral("Контакт с таким номером уже существует."));
        else
            showError(QStringLiteral("Не удалось добавить контакт: %1").arg(details));
        return;
    }
    log(QStringLiteral("[INSERT] Добавлен контакт: %1, id=%2").arg(contactName, query.lastInsertId().toString()));
    m_model->select();
    refreshGroups();
    refreshStatus();
}

void MainWindow::removeSelected()
{
    if (!modelReady())
        return;
    const QModelIndexList selected = m_table->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        showError(QStringLiteral("Сначала выделите одну или несколько строк."));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("Удаление"),
                              QStringLiteral("Удалить выделенные записи (%1)?").arg(selected.size())) != QMessageBox::Yes)
        return;
    QList<int> rows;
    for (const QModelIndex &index : selected)
        rows.append(index.row());
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    for (int row : rows)
        m_model->removeRows(row, 1);
    if (!m_model->submitAll()) {
        showError(QStringLiteral("Удаление не выполнено: %1").arg(m_model->lastError().text()));
        m_model->revertAll();
        m_model->select();
        return;
    }
    log(QStringLiteral("[DELETE] Удалено записей: %1").arg(rows.size()));
    refreshGroups();
    refreshStatus();
}

void MainWindow::saveChanges()
{
    if (!modelReady()) return;
    if (!m_model->isDirty()) {
        log(QStringLiteral("[SUBMIT] Несохранённых изменений нет."));
        return;
    }
    if (!m_model->submitAll()) {
        showError(QStringLiteral("Не удалось сохранить изменения: %1").arg(m_model->lastError().text()));
        m_model->revertAll();
        m_model->select();
        return;
    }
    log(QStringLiteral("[SUBMIT] Изменения сохранены."));
    refreshGroups();
    refreshStatus();
}

void MainWindow::revertChanges()
{
    if (!modelReady()) return;
    m_model->revertAll();
    m_model->select();
    log(QStringLiteral("[REVERT] Изменения отменены."));
    refreshStatus();
}

void MainWindow::refresh()
{
    if (!modelReady()) return;
    m_model->select();
    refreshGroups();
    refreshStatus();
    log(QStringLiteral("[SELECT] Таблица обновлена."));
}

void MainWindow::bulkInsertDemo()
{
    if (!modelReady()) return;
    const int before = m_database.contactCount();
    const QString suffix = QString::number(QDateTime::currentMSecsSinceEpoch()).right(7);
    const QList<Contact> batch = {
        {QStringLiteral("Пакетный контакт 1"), QStringLiteral("+7910") + suffix, QStringLiteral("one@example.com"), QStringLiteral("Пакет")},
        {QStringLiteral("Пакетный контакт 2"), QStringLiteral("+7911") + suffix, QStringLiteral("two@example.com"), QStringLiteral("Пакет")},
        {QStringLiteral("Пакетный контакт 3"), QStringLiteral("+7912") + suffix, QStringLiteral("three@example.com"), QStringLiteral("Пакет")}
    };
    QString error;
    if (!m_database.bulkInsert(batch, &error)) {
        showError(error);
        return;
    }
    m_model->select();
    refreshGroups();
    refreshStatus();
    log(QStringLiteral("[TRANSACTION] Пакет сохранён. Было: %1, стало: %2 (добавлено 3).")
        .arg(before).arg(m_database.contactCount()));
}

void MainWindow::rollbackDemo()
{
    if (!modelReady()) return;
    const QString duplicatePhone = m_database.firstPhone();
    if (duplicatePhone.isEmpty()) {
        showError(QStringLiteral("Нет записей для демонстрации отката."));
        return;
    }
    const int before = m_database.contactCount();
    const QString suffix = QString::number(QDateTime::currentMSecsSinceEpoch()).right(7);
    const QList<Contact> batch = {
        {QStringLiteral("Временная запись 1"), QStringLiteral("+7920") + suffix, QStringLiteral("temp1@example.com"), QStringLiteral("Тест")},
        {QStringLiteral("Временная запись 2"), QStringLiteral("+7921") + suffix, QStringLiteral("temp2@example.com"), QStringLiteral("Тест")},
        {QStringLiteral("Дубликат"), duplicatePhone, QStringLiteral("duplicate@example.com"), QStringLiteral("Тест")}
    };
    QString error;
    const bool inserted = m_database.bulkInsert(batch, &error);
    m_model->select();
    const int after = m_database.contactCount();
    refreshStatus();
    if (!inserted) {
        log(QStringLiteral("[ROLLBACK] Операция отменена: %1").arg(error));
        log(QStringLiteral("[ROLLBACK] Записей до: %1, после: %2. База не изменилась.").arg(before).arg(after));
    } else {
        log(QStringLiteral("[ROLLBACK] Ошибка демонстрации: пакет неожиданно сохранён."));
    }
}

void MainWindow::missingTableDemo()
{
    QSqlQuery query(m_database.connection());
    if (query.exec(QStringLiteral("SELECT * FROM table_that_does_not_exist"))) {
        log(QStringLiteral("[SCHEMA] Тестовый запрос неожиданно выполнен."));
        return;
    }
    const QSqlError error = query.lastError();
    log(QStringLiteral("[SCHEMA] Тип ошибки: %1").arg(static_cast<int>(error.type())));
    log(QStringLiteral("[SCHEMA] Текст ошибки: %1").arg(error.text()));
    QMessageBox::information(this, QStringLiteral("Тест ошибки схемы"),
                             QStringLiteral("Запрос к отсутствующей таблице завершился ожидаемой ошибкой:\n%1").arg(error.text()));
}

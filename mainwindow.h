#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>
#include "database.h"

class QSqlTableModel;
class QTableView;
class QLineEdit;
class QComboBox;
class QLabel;
class QPlainTextEdit;

class MainWindow : public QWidget
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void addContact();
    void removeSelected();
    void saveChanges();
    void revertChanges();
    void refresh();
    void applyFilter();
    void bulkInsertDemo();
    void rollbackDemo();
    void missingTableDemo();

private:
    void setupUi();
    void log(const QString &message);
    void showError(const QString &message);
    void refreshGroups();
    void refreshStatus();
    bool modelReady() const;

    Database m_database;
    QSqlTableModel *m_model = nullptr;
    QTableView *m_table = nullptr;
    QLineEdit *m_search = nullptr;
    QComboBox *m_group = nullptr;
    QLabel *m_pathLabel = nullptr;
    QLabel *m_status = nullptr;
    QPlainTextEdit *m_log = nullptr;
};

#endif

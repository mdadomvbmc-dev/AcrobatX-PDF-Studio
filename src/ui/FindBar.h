#pragma once

#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QWidget>

class FindBar : public QWidget
{
    Q_OBJECT

public:
    explicit FindBar(QWidget *parent = nullptr);

    void setMatchSummary(int current, int total);
    void focusInput();
    QString text() const { return m_input->text(); }

signals:
    void findRequested(const QString &text);
    void findNext();
    void findPrevious();
    void closed();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    QLineEdit *m_input;
    QPushButton *m_previousButton;
    QPushButton *m_nextButton;
    QPushButton *m_closeButton;
    QLabel *m_summary;
};

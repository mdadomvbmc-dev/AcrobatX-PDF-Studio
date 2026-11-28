#include "ui/FindBar.h"

#include <QKeyEvent>
#include <QHBoxLayout>
#include <QShortcut>

FindBar::FindBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("findBar"));

    m_input = new QLineEdit(this);
    m_input->setPlaceholderText(tr("Find in document"));
    m_input->setClearButtonEnabled(true);
    m_input->setFixedWidth(240);

    m_previousButton = new QPushButton(tr("Previous"), this);
    m_nextButton = new QPushButton(tr("Next"), this);
    m_closeButton = new QPushButton(tr("Close"), this);
    m_summary = new QLabel(this);
    m_summary->setMinimumWidth(80);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->addWidget(m_input);
    layout->addWidget(m_previousButton);
    layout->addWidget(m_nextButton);
    layout->addWidget(m_summary, 1, Qt::AlignLeft);
    layout->addWidget(m_closeButton);
    layout->addStretch();

    connect(m_input, &QLineEdit::returnPressed, this, [this] {
        if (!m_input->text().isEmpty())
            emit findRequested(m_input->text());
    });
    connect(m_input, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (text.size() >= 2)
            emit findRequested(text);
    });
    connect(m_nextButton, &QPushButton::clicked, this, &FindBar::findNext);
    connect(m_previousButton, &QPushButton::clicked, this, &FindBar::findPrevious);
    connect(m_closeButton, &QPushButton::clicked, this, &FindBar::closed);
}

void FindBar::setMatchSummary(int current, int total)
{
    if (total <= 0)
        m_summary->setText(tr("No matches"));
    else
        m_summary->setText(tr("%1 of %2").arg(current + 1).arg(total));
}

void FindBar::focusInput()
{
    show();
    raise();
    m_input->setFocus();
    m_input->selectAll();
}

void FindBar::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        emit closed();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (event->modifiers() & Qt::ShiftModifier)
            emit findPrevious();
        else
            emit findNext();
        return;
    }
    QWidget::keyPressEvent(event);
}

void FindBar::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_input->setFocus();
}

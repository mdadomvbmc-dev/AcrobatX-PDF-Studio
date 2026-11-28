#include "ui/OutlinePanel.h"

#include <QTreeWidgetItem>

#include <functional>

OutlinePanel::OutlinePanel(QWidget *parent)
    : QTreeWidget(parent)
{
    setHeaderHidden(true);
    setFrameShape(QFrame::NoFrame);
    setExpandsOnDoubleClick(true);

    connect(this, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item, int) {
        if (item)
            emit pageSelected(item->data(0, Qt::UserRole).toInt());
    });
    connect(this, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item, int) {
        if (item && item->data(0, Qt::UserRole).toInt() >= 0)
            emit pageSelected(item->data(0, Qt::UserRole).toInt());
    });
}

void OutlinePanel::setOutline(const pdf::OutlineItem &root)
{
    clear();
    std::function<void(const pdf::OutlineItem &, QTreeWidgetItem *)> build =
        [&](const pdf::OutlineItem &node, QTreeWidgetItem *parentItem) {
            for (const pdf::OutlineItem &child : node.children) {
                auto *item = new QTreeWidgetItem(parentItem);
                item->setText(0, child.title);
                item->setData(0, Qt::UserRole, child.page);
                if (child.page < 0) {
                    item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
                } else {
                    item->setForeground(0, palette().color(QPalette::Link));
                }
                if (!child.children.empty()) {
                    build(child, item);
                    item->setExpanded(child.open);
                }
            }
        };
    setUpdatesEnabled(false);
    build(root, invisibleRootItem());
    setUpdatesEnabled(true);
}

void OutlinePanel::clearOutline()
{
    clear();
}

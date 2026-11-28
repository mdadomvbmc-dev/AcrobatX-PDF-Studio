#include <QtTest/QtTest>

#include <QSettings>
#include <QTemporaryDir>

class TestRecentFiles : public QObject
{
    Q_OBJECT

private slots:
    void recentOrdering()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString ini = dir.path() + QStringLiteral("/settings.ini");

        {
            QSettings settings(ini, QSettings::IniFormat);
            QStringList recent;
            recent << QStringLiteral("a.pdf") << QStringLiteral("b.pdf");
            settings.setValue(QStringLiteral("general/recentDocuments"), recent);
            settings.sync();
        }
        {
            QSettings settings(ini, QSettings::IniFormat);
            QStringList recent = settings.value(QStringLiteral("general/recentDocuments")).toStringList();

            recent.removeAll(QStringLiteral("a.pdf"));
            recent.prepend(QStringLiteral("a.pdf"));
            while (recent.size() > 15)
                recent.removeLast();
            settings.setValue(QStringLiteral("general/recentDocuments"), recent);
            settings.sync();

            QSettings verify(ini, QSettings::IniFormat);
            const QStringList updated = verify
                                            .value(QStringLiteral("general/recentDocuments"))
                                            .toStringList();
            QCOMPARE(updated.first(), QStringLiteral("a.pdf"));
            QCOMPARE(updated.size(), 2);
        }
    }
};

QTEST_MAIN(TestRecentFiles)
#include "test_recentfiles.moc"

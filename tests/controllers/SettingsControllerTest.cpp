#include <QCoreApplication>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include "controllers/SettingsController.hpp"

class SettingsControllerTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    void WrittenRecentHsmIsReadBack();
    void WrittenRecentWorkspaceIsReadBack();
    void PersistsAcrossInstances();
    void MostRecentFirstAndDeduplicated();
    void ListIsLimitedToTenEntries();
    void EmptyPathIsIgnored();
    void RemoveAndClear();

private:
    QTemporaryDir mDir;
};

void SettingsControllerTest::initTestCase() {
    QVERIFY(mDir.isValid());
    // Isolate QSettings from the user's real configuration.
    QCoreApplication::setOrganizationName("hsm-ide-unit-test");
    QCoreApplication::setApplicationName("SettingsControllerTest");
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, mDir.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, mDir.path());
}

void SettingsControllerTest::init() {
    QSettings().clear();
}

void SettingsControllerTest::WrittenRecentHsmIsReadBack() {
    SettingsController settings;

    QVERIFY(settings.recentHsm().isEmpty());
    settings.addRecentHsm("/tmp/a.scxml");
    QCOMPARE(settings.recentHsm(), QStringList{"/tmp/a.scxml"});
    QVERIFY(settings.recentWorkspaces().isEmpty());
}

void SettingsControllerTest::WrittenRecentWorkspaceIsReadBack() {
    SettingsController settings;

    settings.addRecentWorkspace("/work/ws1");
    QCOMPARE(settings.recentWorkspaces(), QStringList{"/work/ws1"});
    QVERIFY(settings.recentHsm().isEmpty());
}

void SettingsControllerTest::PersistsAcrossInstances() {
    {
        SettingsController first;
        first.addRecentHsm("/tmp/a.scxml");
        first.addRecentWorkspace("/work/ws1");
    }

    SettingsController second;
    QCOMPARE(second.recentHsm(), QStringList{"/tmp/a.scxml"});
    QCOMPARE(second.recentWorkspaces(), QStringList{"/work/ws1"});
}

void SettingsControllerTest::MostRecentFirstAndDeduplicated() {
    SettingsController settings;

    settings.addRecentHsm("/a");
    settings.addRecentHsm("/b");
    settings.addRecentHsm("/a");

    QCOMPARE(settings.recentHsm(), (QStringList{"/a", "/b"}));
}

void SettingsControllerTest::ListIsLimitedToTenEntries() {
    SettingsController settings;

    for (int i = 0; i < 15; ++i) {
        settings.addRecentHsm(QString("/file%1").arg(i));
    }

    QCOMPARE(settings.recentHsm().size(), 10);
    QCOMPARE(settings.recentHsm().first(), QString("/file14"));
    QCOMPARE(settings.recentHsm().last(), QString("/file5"));
}

void SettingsControllerTest::EmptyPathIsIgnored() {
    SettingsController settings;

    settings.addRecentHsm("");
    settings.addRecentWorkspace("");
    settings.removeRecentHsm("");
    QVERIFY(settings.recentHsm().isEmpty());
    QVERIFY(settings.recentWorkspaces().isEmpty());
}

void SettingsControllerTest::RemoveAndClear() {
    SettingsController settings;

    settings.addRecentHsm("/a");
    settings.addRecentHsm("/b");
    settings.addRecentWorkspace("/w1");
    settings.addRecentWorkspace("/w2");

    settings.removeRecentHsm("/a");
    settings.removeRecentHsm("/not-there");
    settings.removeRecentWorkspace("/w1");
    QCOMPARE(settings.recentHsm(), QStringList{"/b"});
    QCOMPARE(settings.recentWorkspaces(), QStringList{"/w2"});
    QCOMPARE(SettingsController().recentHsm(), QStringList{"/b"});

    settings.clearRecentHsm();
    settings.clearRecentWorkspaces();
    QVERIFY(settings.recentHsm().isEmpty());
    QVERIFY(settings.recentWorkspaces().isEmpty());
    QVERIFY(SettingsController().recentHsm().isEmpty());
    QVERIFY(SettingsController().recentWorkspaces().isEmpty());
}

int runSettingsControllerTest(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    SettingsControllerTest tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "SettingsControllerTest.moc"

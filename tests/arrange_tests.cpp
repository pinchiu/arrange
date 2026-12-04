#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"

namespace {
const char *kMonitors = R"([
  {
    "id": 0, "name": "eDP-1", "description": "Acme 14\" panel", "make": "Acme", "model": "Laptop Panel",
    "serial": "", "width": 2880, "height": 1800, "physicalWidth": 300, "physicalHeight": 190,
    "refreshRate": 120.0, "x": 0, "y": 0, "scale": 2.0, "transform": 0, "focused": true,
    "vrr": false, "disabled": false, "mirrorOf": "none",
    "colorManagementPreset": "srgb", "currentFormat": "XRGB8888",
    "sdrBrightness": 1, "sdrSaturation": 1,
    "hardwareDetails": { "vrrCapable": false, "hdr": false },
    "availableModes": ["2880x1800@120.00Hz", "2880x1800@60.00Hz", "1920x1200@120.00Hz"]
  },
  {
    "id": 1, "name": "HDMI-A-1", "description": "Demo 55\" 4K TV", "make": "Demo",
    "model": "4K TV", "serial": "DEMO0001", "width": 3840, "height": 2160,
    "physicalWidth": 1210, "physicalHeight": 680, "refreshRate": 60.0, "x": 1440, "y": 0,
    "scale": 1.5, "transform": 0, "focused": false, "vrr": false, "disabled": false,
    "mirrorOf": "none", "colorManagementPreset": "srgb", "currentFormat": "XRGB2101010",
    "sdrBrightness": 1.1, "sdrSaturation": 0.95,
    "hardwareDetails": { "vrrCapable": true, "hdr": true },
    "availableModes": ["3840x2160@60.00Hz", "3840x2160@59.94Hz", "2560x1440@120.00Hz",
                       "1920x1080@120.00Hz", "1920x1080@60.00Hz"]
  }
])";

const char *kOriginalConfig = "-- original config\nhl.env(\"GDK_SCALE\", 2)\n";

void write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

QByteArray read(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

struct Fixture {
    QString hyprctl;
    QString configDir;
    QString configFile;
    QString reloadLog;
    QString failFlag;
    QString json;
};

Fixture setup(QTemporaryDir &dir, const QByteArray &monitors = kMonitors,
              const QByteArray &config = kOriginalConfig) {
    Fixture fixture;
    fixture.configDir = dir.path() + "/config";
    fixture.json = dir.path() + "/monitors.json";
    fixture.configFile = fixture.configDir + "/monitors.lua";
    fixture.reloadLog = dir.path() + "/reload.log";
    fixture.failFlag = dir.path() + "/fail-reload";
    QDir().mkpath(fixture.configDir);
    QDir().mkpath(dir.path() + "/bin");

    write(fixture.json, monitors);
    write(fixture.configDir + "/hyprland.lua", "require(\"config.monitors\")\n");
    write(fixture.configFile, config);

    fixture.hyprctl = dir.path() + "/bin/hyprctl";
    const QByteArray script = "#!/bin/sh\n"
                              "if [ \"$1\" = \"monitors\" ]; then exec cat '" + fixture.json.toUtf8() + "'; fi\n"
                              "if [ \"$1\" = \"reload\" ]; then "
                              "if [ -f '" + fixture.failFlag.toUtf8() + "' ]; then rm -f '"
                              + fixture.failFlag.toUtf8() + "'; exit 1; fi; "
                              "echo '---' >> '" + fixture.reloadLog.toUtf8()
                              + "'; cat '" + fixture.configFile.toUtf8() + "' >> '" + fixture.reloadLog.toUtf8()
                              + "'; exit 0; fi\n"
                              "if [ \"$1\" = \"configerrors\" ]; then exit 0; fi\n"
                              "exit 0\n";
    write(fixture.hyprctl, script);
    QFile::setPermissions(fixture.hyprctl, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return fixture;
}

QJsonArray monitorsArray() {
    return QJsonDocument::fromJson(QByteArray(kMonitors)).array();
}

QQuickItem *findItem(QQuickItem *root, const QString &name) {
    if (root->objectName() == name)
        return root;
    for (QQuickItem *child : root->childItems())
        if (QQuickItem *found = findItem(child, name))
            return found;
    return nullptr;
}
} // namespace

class ArrangeTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        qputenv("QT_QUICK_BACKEND", "software");
        QQuickStyle::setStyle("Material");
    }

    void parsesMonitorsAndModes()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        Backend backend(fixture.hyprctl, fixture.configDir);

        QVERIFY(backend.ready());
        QCOMPARE(backend.rowCount(), 2);
        QCOMPARE(backend.enabledCount(), 2);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::NameRole).toString(), QString("eDP-1"));
        QCOMPARE(backend.data(backend.index(0, 0), Backend::LogicalWidthRole).toInt(), 1440);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::LogicalHeightRole).toInt(), 900);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::LogicalWidthRole).toInt(), 2560);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::ModeTextRole).toString(),
                 QString("3840 × 2160 · 60 Hz"));
        QCOMPARE(backend.configPath(), fixture.configFile);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::TenBitRole).toBool(), false);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::TenBitRole).toBool(), true);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::HdrCapableRole).toBool(), true);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::ColorPresetRole).toString(), QString("srgb"));
        QVERIFY(!backend.dirty());
    }

    void transformAndScaleFollowLayout()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        Backend backend(fixture.hyprctl, fixture.configDir);

        backend.setTransform(0, 1);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::LogicalWidthRole).toInt(), 900);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::LogicalHeightRole).toInt(), 1440);

        backend.setScale(0, 1.5);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::LogicalWidthRole).toInt(), 1200);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::LogicalHeightRole).toInt(), 1920);
        QVERIFY(backend.dirty());

        backend.undo();
        backend.undo();
        QCOMPARE(backend.data(backend.index(0, 0), Backend::LogicalWidthRole).toInt(), 1440);
        QVERIFY(!backend.dirty());
        QVERIFY(backend.canRedo());
    }

    void resolutionKeepsMatchingRefresh()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        Backend backend(fixture.hyprctl, fixture.configDir);

        QSignalSpy selected(&backend, &Backend::selectedChanged);
        backend.setResolution(1, 1920, 1080);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::WidthRole).toInt(), 1920);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::RefreshRole).toDouble(), 60.0);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::LogicalWidthRole).toInt(), 1280);
        QVERIFY(selected.count() > 0);

        backend.setRefreshRate(1, 120.0);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::RefreshRole).toDouble(), 120.0);
    }

    void makeMainMovesTheOrigintoTheSelectedScreen()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        Backend backend(fixture.hyprctl, fixture.configDir);

        backend.makeMain(1);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::XRole).toInt(), 0);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::XRole).toInt(), -1440);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::MainRole).toBool(), true);
    }

    void autoArrangeUsesLogicalWidths()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        Backend backend(fixture.hyprctl, fixture.configDir);

        backend.beginDrag(0);
        backend.dragTo(0, 500, 200);
        backend.endDrag();
        QCOMPARE(backend.data(backend.index(0, 0), Backend::XRole).toInt(), 500);

        backend.autoArrange();
        QCOMPARE(backend.data(backend.index(0, 0), Backend::XRole).toInt(), 0);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::YRole).toInt(), 0);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::XRole).toInt(), 1440);

        backend.undo();
        QCOMPARE(backend.data(backend.index(0, 0), Backend::XRole).toInt(), 500);
    }

    void hdrAndColorSettings()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        Backend backend(fixture.hyprctl, fixture.configDir);

        QCOMPARE(backend.data(backend.index(1, 0), Backend::HdrCapableRole).toBool(), true);
        backend.setHdr(1, true);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::ColorPresetRole).toString(), QString("hdr"));
        QCOMPARE(backend.data(backend.index(1, 0), Backend::HdrRole).toBool(), true);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::TenBitRole).toBool(), true);
        QVERIFY(backend.data(backend.index(1, 0), Backend::SdrBrightnessRole).toDouble() >= 1.2);

        backend.setTenBit(1, false);
        backend.setSdrBrightness(1, 1.25);
        backend.setSdrSaturation(1, 0.9);
        QVERIFY(backend.dirty());
        const QString block = backend.configBlock();
        QVERIFY(block.contains("cm = \"hdr\""));
        QVERIFY(block.contains("bitdepth = 8"));
        QVERIFY(block.contains("sdrbrightness = 1.25"));
        QVERIFY(block.contains("sdrsaturation = 0.9"));

        backend.setColorPreset(1, "wide");
        QCOMPARE(backend.data(backend.index(1, 0), Backend::HdrRole).toBool(), false);
        backend.setHdr(1, true);
        backend.setHdr(1, false);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::ColorPresetRole).toString(), QString("wide"));

        backend.undo();
        QCOMPARE(backend.data(backend.index(1, 0), Backend::ColorPresetRole).toString(), QString("hdr"));

        backend.resetToSdr(1);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::ColorPresetRole).toString(), QString("srgb"));
        QCOMPARE(backend.data(backend.index(1, 0), Backend::HdrRole).toBool(), false);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::SdrBrightnessRole).toDouble(), 1.0);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::SdrSaturationRole).toDouble(), 1.0);
    }

    void mirrorRulesAreValidated()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        Backend backend(fixture.hyprctl, fixture.configDir);

        backend.setMirror(1, "eDP-1");
        QCOMPARE(backend.data(backend.index(1, 0), Backend::MirrorRole).toString(), QString("eDP-1"));
        QCOMPARE(backend.layout().size(), 1);

        backend.setMirror(0, "HDMI-A-1");
        QVERIFY(!backend.error().isEmpty());
        QVERIFY(backend.data(backend.index(0, 0), Backend::MirrorRole).toString().isEmpty());

        backend.setMirror(0, "eDP-1");
        QVERIFY(!backend.error().isEmpty());
    }

    void lastEnabledDisplayCannotBeTurnedOff()
    {
        QTemporaryDir dir;
        QJsonArray monitors = monitorsArray();
        QJsonObject first = monitors.at(0).toObject();
        first["disabled"] = true;
        first["width"] = 0;
        first["height"] = 0;
        first["refreshRate"] = 0;
        monitors.replace(0, first);
        const Fixture fixture = setup(dir, QJsonDocument(monitors).toJson());

        Backend backend(fixture.hyprctl, fixture.configDir);
        QCOMPARE(backend.enabledCount(), 1);

        backend.setEnabled(1, false);
        QVERIFY(!backend.error().isEmpty());
        QCOMPARE(backend.enabledCount(), 1);

        backend.setEnabled(0, true);
        QCOMPARE(backend.enabledCount(), 2);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::LogicalWidthRole).toInt(), 1440);

        backend.setEnabled(1, false);
        QCOMPARE(backend.enabledCount(), 1);
        QVERIFY(backend.configBlock().contains("disabled = true"));
    }

    void upsertBlockPreservesTheRestOfTheFile()
    {
        const QString first = "local x = 1\n\n-- >>> arrange >>>\nold\n-- <<< arrange <<<\n\nhl.env(\"GDK_SCALE\", 2)\n";
        const QString block = "-- >>> arrange >>>\nnew\n-- <<< arrange <<<";
        const QString result = Backend::upsertBlock(first, block);

        QCOMPARE(result.count("-- >>> arrange >>>"), 1);
        QVERIFY(result.contains("local x = 1"));
        QVERIFY(result.contains("hl.env(\"GDK_SCALE\", 2)"));
        QVERIFY(result.contains("new"));
        QVERIFY(!result.contains("old"));

        const QString appended = Backend::upsertBlock("local x = 1\n", block);
        QCOMPARE(appended.count("-- >>> arrange >>>"), 1);
        QVERIFY(appended.contains("local x = 1\n\n"));
    }

    void applyWritesBlockAndRevertRestoresTheLiveLayout()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        Backend backend(fixture.hyprctl, fixture.configDir);

        backend.setScale(0, 1.5);
        QVERIFY(backend.dirty());

        QSignalSpy pending(&backend, &Backend::pendingChanged);
        backend.apply();
        QVERIFY(backend.pending());
        QCOMPARE(backend.secondsLeft(), 20);
        QVERIFY(pending.count() > 0);
        QVERIFY(!backend.dirty());

        const QByteArray applied = read(fixture.configFile);
        QVERIFY(applied.contains("-- >>> arrange >>>"));
        QVERIFY(applied.contains("output = \"eDP-1\""));
        QVERIFY(applied.contains("scale = 1.5000"));
        QVERIFY(applied.contains("cm = \"srgb\""));
        QVERIFY(applied.contains("bitdepth = 10"));
        QVERIFY(applied.contains("hl.env(\"GDK_SCALE\", 2)"));
        QCOMPARE(applied.count("-- >>> arrange >>>"), 1);
        QVERIFY(QFile::exists(fixture.configFile + ".arrange-backup"));

        backend.revert();
        QVERIFY(!backend.pending());
        const QByteArray restored = read(fixture.configFile);
        QVERIFY(restored.contains("-- >>> arrange >>>"));
        QCOMPARE(restored.count("-- >>> arrange >>>"), 1);
        const int edp = restored.indexOf("output = \"eDP-1\"");
        QVERIFY(edp >= 0);
        QVERIFY(restored.indexOf("scale = 2.0000", edp) > edp);
        QVERIFY(restored.contains("hl.env(\"GDK_SCALE\", 2)"));
        QCOMPARE(read(fixture.configFile + ".arrange-backup"), QByteArray(kOriginalConfig));
        QCOMPARE(backend.data(backend.index(0, 0), Backend::ScaleRole).toDouble(), 2.0);

        const QByteArray reloads = read(fixture.reloadLog);
        QCOMPARE(reloads.count("---"), 2);
        QVERIFY(reloads.contains("scale = 1.5000"));
        QVERIFY(reloads.lastIndexOf("scale = 2.0000") > reloads.indexOf("scale = 1.5000"));
    }

    void failedApplyRestoresTheLiveLayout()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        Backend backend(fixture.hyprctl, fixture.configDir);

        backend.setScale(0, 1.5);
        write(fixture.failFlag, "");

        backend.apply();
        QVERIFY(!backend.pending());
        QVERIFY(!backend.error().isEmpty());

        const QByteArray content = read(fixture.configFile);
        QVERIFY(content.contains("-- >>> arrange >>>"));
        const int edp = content.indexOf("output = \"eDP-1\"");
        QVERIFY(edp >= 0);
        QVERIFY(content.indexOf("scale = 2.0000", edp) > edp);
        QCOMPARE(read(fixture.configFile + ".arrange-backup"), QByteArray(kOriginalConfig));
        QCOMPARE(read(fixture.reloadLog).count("---"), 1);
    }

    void keepLeavesTheWrittenBlock()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        Backend backend(fixture.hyprctl, fixture.configDir);

        backend.setResolution(1, 1920, 1080);
        backend.apply();
        QVERIFY(backend.pending());
        backend.keep();
        QVERIFY(!backend.pending());
        QVERIFY(!backend.dirty());
        QVERIFY(read(fixture.configFile).contains("mode = \"1920x1080@60\""));
    }

    void themeAndTranslatorFallBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));

        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\nred = \"#aa2222\"\n");
        Theme colored(dir.path());
        QCOMPARE(colored.accent(), QString("#112233"));
        QCOMPARE(colored.danger(), QString("#aa2222"));
        QCOMPARE(colored.accentForeground(), QString("white"));

        write(dir.path() + "/language", "zh-TW\n");
        write(dir.path() + "/zh-TW.json", R"({"Save": "儲存", "%n clips": {"other": "%n 個片段"}})");
        write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"}})");
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("zh-TW"));
        QCOMPARE(translator.translate("Main", "Save"), QString("儲存"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 3), QString("%n 個片段"));
    }

    void qmlWindowRendersAndPendingCardAppears()
    {
        QTemporaryDir dir;
        const Fixture fixture = setup(dir);
        qputenv("ARRANGE_HYPRCTL", fixture.hyprctl.toUtf8());
        qputenv("ARRANGE_CONFIG_DIR", fixture.configDir.toUtf8());
        qputenv("ARRANGE_LANGUAGE", "en");

        Theme theme(dir.path() + "/theme");
        Backend backend;
        Translator translator(dir.path() + "/language", ":/i18n");

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(400);

        const QString shots = qEnvironmentVariable("ARRANGE_TEST_SHOTS");
        if (!shots.isEmpty())
            QDir().mkpath(shots);

        QImage mainShot = window->grabWindow();
        QVERIFY(!mainShot.isNull());
        QCOMPARE(mainShot.size(), QSize(1120, 840));
        if (!shots.isEmpty())
            QVERIFY(mainShot.save(shots + "/main.png"));

        // The app must remain usable when Hyprland tiles it to a half screen.
        window->resize(625, 665);
        QTest::qWait(250);
        QImage narrowShot = window->grabWindow();
        QVERIFY(!narrowShot.isNull());
        QCOMPARE(narrowShot.size(), QSize(625, 665));
        if (!shots.isEmpty())
            QVERIFY(narrowShot.save(shots + "/narrow.png"));
        window->resize(1120, 840);
        QTest::qWait(200);

        // Picking the second resolution updates the model and the window.
        QQuickItem *combo = findItem(window->contentItem(), "combo-resolution");
        QVERIFY(combo);
        combo->forceActiveFocus();
        const QPointF comboCenter = combo->mapToScene(QPointF(combo->width() / 2, combo->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, comboCenter.toPoint());
        QTest::qWait(250);
        QImage popupShot = window->grabWindow();
        QVERIFY(!popupShot.isNull());
        if (!shots.isEmpty())
            QVERIFY(popupShot.save(shots + "/popup.png"));
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Return);
        QTest::qWait(200);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::WidthRole).toInt(), 1920);
        QCOMPARE(backend.data(backend.index(0, 0), Backend::HeightRole).toInt(), 1200);
        backend.undo();
        QTest::qWait(100);

        // Dragging the second screen changes its position and marks the layout dirty.
        QQuickItem *screen = findItem(window->contentItem(), "screen-HDMI-A-1");
        QVERIFY(screen);
        const QPoint start = screen->mapToScene(QPointF(screen->width() / 2, screen->height() / 2)).toPoint();
        const int beforeDrag = backend.data(backend.index(1, 0), Backend::XRole).toInt();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
        for (int step = 1; step <= 4; ++step) {
            QTest::mouseMove(window, start + QPoint(-20 * step, 8 * step));
            QTest::qWait(25);
        }
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, start + QPoint(-80, 32));
        QTest::qWait(150);
        const int afterDrag = backend.data(backend.index(1, 0), Backend::XRole).toInt();
        QVERIFY(afterDrag != beforeDrag);
        QVERIFY(backend.dirty());
        backend.refresh();
        QTest::qWait(100);

        QVERIFY(window->setProperty("helpVisible", true));
        QTest::qWait(160);
        QImage helpShot = window->grabWindow();
        QVERIFY(!helpShot.isNull());
        if (!shots.isEmpty())
            QVERIFY(helpShot.save(shots + "/help.png"));
        window->setProperty("helpVisible", false);

        // The color tab exposes HDR, 10-bit and the SDR controls.
        backend.setSelectedRow(1);
        QQuickItem *colorTab = findItem(window->contentItem(), "tab-color");
        QVERIFY(colorTab);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          colorTab->mapToScene(QPointF(colorTab->width() / 2, colorTab->height() / 2)).toPoint());
        QTest::qWait(160);
        QImage colorShot = window->grabWindow();
        QVERIFY(!colorShot.isNull());
        if (!shots.isEmpty())
            QVERIFY(colorShot.save(shots + "/color.png"));

        QQuickItem *hdrToggle = findItem(window->contentItem(), "hdr-toggle");
        QVERIFY(hdrToggle);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          hdrToggle->mapToScene(QPointF(hdrToggle->width() / 2, hdrToggle->height() / 2)).toPoint());
        QTest::qWait(160);
        QCOMPARE(backend.data(backend.index(1, 0), Backend::HdrRole).toBool(), true);
        QImage hdrShot = window->grabWindow();
        QVERIFY(!hdrShot.isNull());
        if (!shots.isEmpty())
            QVERIFY(hdrShot.save(shots + "/color-hdr.png"));
        backend.undo();
        QTest::qWait(80);

        QQuickItem *displayTab = findItem(window->contentItem(), "tab-display");
        QVERIFY(displayTab);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          displayTab->mapToScene(QPointF(displayTab->width() / 2, displayTab->height() / 2)).toPoint());
        QTest::qWait(80);

        backend.setScale(0, 1.5);
        backend.apply();
        QVERIFY(backend.pending());
        QTest::qWait(160);
        QImage pendingShot = window->grabWindow();
        QVERIFY(!pendingShot.isNull());
        if (!shots.isEmpty())
            QVERIFY(pendingShot.save(shots + "/pending.png"));

        backend.revert();
        QVERIFY(!backend.pending());
        QTest::qWait(80);
    }
};

QTEST_MAIN(ArrangeTests)
#include "arrange_tests.moc"

#include "backend.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtMath>
#include <algorithm>

namespace {
const QString kBlockStart = QStringLiteral("-- >>> arrange >>>");
const QString kBlockEnd = QStringLiteral("-- <<< arrange <<<");
} // namespace

Backend::Backend(const QString &hyprctl, const QString &configDirectory, QObject *parent)
    : QAbstractListModel(parent) {
    m_hyprctl = !hyprctl.isEmpty() ? hyprctl : qEnvironmentVariable("ARRANGE_HYPRCTL");
    if (m_hyprctl.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE"))
        m_hyprctl = QStandardPaths::findExecutable("hyprctl");

    m_configDirectory = !configDirectory.isEmpty() ? configDirectory : qEnvironmentVariable("ARRANGE_CONFIG_DIR");
    if (m_configDirectory.isEmpty())
        m_configDirectory = QDir::homePath() + "/.config/hypr";
    m_configPath = detectConfigFile(m_configDirectory);

    m_countdown.setInterval(1000);
    connect(&m_countdown, &QTimer::timeout, this, [this] {
        if (!m_pending)
            return;
        if (m_secondsLeft <= 1) {
            revert();
            return;
        }
        --m_secondsLeft;
        emit secondsLeftChanged();
    });

    if (m_hyprctl.isEmpty()) {
        setError(tr("Hyprland is not running."));
        return;
    }

    refresh();
}

Backend::~Backend() {
    if (!m_pending)
        return;
    m_countdown.stop();
    QString detail;
    if (!restoreLiveLayout(&detail)) {
        restoreConfig();
        runHyprctl({"reload"}, nullptr, nullptr, 5000);
    }
    m_beforeApplyScreens.clear();
}

int Backend::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_screens.size();
}

QHash<int, QByteArray> Backend::roleNames() const {
    return {
        {NameRole, "name"},
        {LabelRole, "label"},
        {DescriptionRole, "description"},
        {NumberRole, "number"},
        {EnabledRole, "enabled"},
        {XRole, "x"},
        {YRole, "y"},
        {LogicalWidthRole, "logicalWidth"},
        {LogicalHeightRole, "logicalHeight"},
        {WidthRole, "width"},
        {HeightRole, "height"},
        {RefreshRole, "refresh"},
        {ModeTextRole, "modeText"},
        {ResolutionTextRole, "resolutionText"},
        {RefreshTextRole, "refreshText"},
        {ScaleRole, "scale"},
        {ScaleTextRole, "scaleText"},
        {TransformRole, "transform"},
        {MirrorRole, "mirror"},
        {MirrorNumberRole, "mirrorNumber"},
        {MirrorCountRole, "mirrorCount"},
        {VrrRole, "vrr"},
        {VrrCapableRole, "vrrCapable"},
        {ColorPresetRole, "colorPreset"},
        {HdrRole, "hdr"},
        {HdrCapableRole, "hdrCapable"},
        {TenBitRole, "tenBit"},
        {SdrBrightnessRole, "sdrBrightness"},
        {SdrSaturationRole, "sdrSaturation"},
        {MainRole, "main"},
        {PpiRole, "ppi"},
        {DiagonalRole, "diagonal"},
    };
}

QVariant Backend::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_screens.size())
        return {};

    const Screen &screen = m_screens.at(index.row());
    const int row = index.row();

    switch (role) {
    case NameRole:
        return screen.name;
    case LabelRole:
        return labelFor(screen);
    case DescriptionRole:
        return screen.description;
    case NumberRole:
        return row + 1;
    case EnabledRole:
        return screen.enabled;
    case XRole:
        return screen.x;
    case YRole:
        return screen.y;
    case LogicalWidthRole:
        return logicalWidth(screen);
    case LogicalHeightRole:
        return logicalHeight(screen);
    case WidthRole:
        return screen.width;
    case HeightRole:
        return screen.height;
    case RefreshRole:
        return screen.refresh;
    case ModeTextRole:
        if (screen.width <= 0 || screen.height <= 0)
            return tr("Preferred");
        return QStringLiteral("%1 × %2 · %3")
            .arg(QString::number(screen.width), QString::number(screen.height),
                 formatNumber(screen.refresh, 2) + " Hz");
    case ResolutionTextRole:
        return screen.width > 0 ? QStringLiteral("%1 × %2").arg(screen.width).arg(screen.height)
                                : tr("Preferred");
    case RefreshTextRole:
        return formatNumber(screen.refresh, 2) + " Hz";
    case ScaleRole:
        return screen.scale;
    case ScaleTextRole:
        return formatNumber(screen.scale * 100.0, 0) + "%";
    case TransformRole:
        return screen.transform;
    case MirrorRole:
        return screen.mirror;
    case MirrorNumberRole:
        return rowForName(screen.mirror) + 1;
    case MirrorCountRole: {
        int count = 0;
        for (const Screen &other : m_screens)
            if (other.enabled && other.mirror == screen.name)
                ++count;
        return count;
    }
    case VrrRole:
        return screen.vrr;
    case VrrCapableRole:
        return screen.vrrCapable;
    case ColorPresetRole:
        return screen.cm;
    case HdrRole:
        return isHdrPreset(screen.cm);
    case HdrCapableRole:
        return screen.hdrCapable;
    case TenBitRole:
        return screen.tenBit;
    case SdrBrightnessRole:
        return screen.sdrBrightness;
    case SdrSaturationRole:
        return screen.sdrSaturation;
    case MainRole:
        return screen.enabled && screen.mirror.isEmpty() && screen.x == 0 && screen.y == 0;
    case PpiRole: {
        if (screen.physicalWidth <= 0 || screen.physicalHeight <= 0 || screen.width <= 0)
            return 0;
        const double inches = std::hypot(screen.physicalWidth, screen.physicalHeight) / 25.4;
        return inches > 0 ? qRound(std::hypot(screen.width, screen.height) / inches) : 0;
    }
    case DiagonalRole: {
        if (screen.physicalWidth <= 0 || screen.physicalHeight <= 0)
            return 0.0;
        return qRound(std::hypot(screen.physicalWidth, screen.physicalHeight) / 25.4 * 10.0) / 10.0;
    }
    default:
        return {};
    }
}

QString Backend::formatNumber(double value, int decimals) {
    QString text = QString::number(value, 'f', decimals);
    if (text.contains('.')) {
        while (text.endsWith('0'))
            text.chop(1);
        if (text.endsWith('.'))
            text.chop(1);
    }
    return text;
}

bool Backend::isHdrPreset(const QString &preset) {
    return preset == QLatin1String("hdr") || preset == QLatin1String("hdredid");
}

QString Backend::labelFor(const Screen &screen) {
    QString label = screen.model.trimmed();
    if (label.isEmpty())
        label = screen.description.trimmed();
    const QString make = screen.make.trimmed();
    if (!make.isEmpty() && !label.startsWith(make, Qt::CaseInsensitive))
        label = make + " " + label;
    if (label.trimmed().isEmpty())
        label = screen.name;
    return label.trimmed();
}

int Backend::logicalWidth(const Screen &screen) {
    int width = screen.width;
    int height = screen.height;
    if (screen.transform % 2 == 1)
        std::swap(width, height);
    const double scale = screen.scale > 0 ? screen.scale : 1.0;
    return qMax(1, qRound(width / scale));
}

int Backend::logicalHeight(const Screen &screen) {
    int width = screen.width;
    int height = screen.height;
    if (screen.transform % 2 == 1)
        std::swap(width, height);
    const double scale = screen.scale > 0 ? screen.scale : 1.0;
    return qMax(1, qRound(height / scale));
}

QString Backend::modeString(const Screen &screen) {
    if (screen.preferredOnly || screen.width <= 0 || screen.height <= 0)
        return QStringLiteral("preferred");
    return QStringLiteral("%1x%2@%3")
        .arg(screen.width)
        .arg(screen.height)
        .arg(formatNumber(screen.refresh, 2));
}

QString Backend::escapeLua(const QString &value) {
    QString escaped = value;
    escaped.replace('\\', "\\\\");
    escaped.replace('"', "\\\"");
    escaped.replace('\n', "\\n");
    return escaped;
}

QString Backend::configBlock() const {
    return configBlockFor(m_screens);
}

QString Backend::configBlockFor(const QList<Screen> &screens) const {
    QStringList lines;
    lines << kBlockStart;
    lines << QStringLiteral("-- Generated by Arrange. Changes inside this block are replaced.");
    for (const Screen &screen : screens) {
        lines << QStringLiteral("hl.monitor({");
        lines << QStringLiteral("    output = \"%1\",").arg(escapeLua(screen.name));
        if (!screen.enabled) {
            lines << QStringLiteral("    disabled = true,");
            lines << QStringLiteral("})");
            continue;
        }
        lines << QStringLiteral("    mode = \"%1\",").arg(modeString(screen));
        lines << QStringLiteral("    position = \"%1x%2\",").arg(screen.x).arg(screen.y);
        lines << QStringLiteral("    scale = %1,").arg(QString::number(screen.scale, 'f', 4));
        lines << QStringLiteral("    transform = %1,").arg(screen.transform);
        lines << QStringLiteral("    cm = \"%1\",").arg(screen.cm);
        lines << QStringLiteral("    bitdepth = %1,").arg(screen.tenBit ? 10 : 8);
        if (!screen.mirror.isEmpty())
            lines << QStringLiteral("    mirror = \"%1\",").arg(escapeLua(screen.mirror));
        if (screen.vrrCapable)
            lines << QStringLiteral("    vrr = %1,").arg(screen.vrr ? 1 : 0);
        lines << QStringLiteral("    sdrbrightness = %1,").arg(formatNumber(screen.sdrBrightness, 2));
        lines << QStringLiteral("    sdrsaturation = %1,").arg(formatNumber(screen.sdrSaturation, 2));
        lines << QStringLiteral("})");
    }
    lines << kBlockEnd;
    return lines.join('\n');
}

QString Backend::upsertBlock(const QString &content, const QString &block) {
    const int start = content.indexOf(kBlockStart);
    const int end = content.indexOf(kBlockEnd);
    if (start >= 0 && end > start) {
        const int endOfLine = end + kBlockEnd.size();
        QString result = content.left(start) + block + content.mid(endOfLine);
        if (!result.endsWith('\n'))
            result += '\n';
        return result;
    }

    QString result = content;
    if (!result.isEmpty()) {
        if (!result.endsWith('\n'))
            result += '\n';
        if (!result.endsWith("\n\n"))
            result += '\n';
    }
    result += block;
    if (!result.endsWith('\n'))
        result += '\n';
    return result;
}

QString Backend::configPathShort() const {
    const QString home = QDir::homePath();
    return m_configPath.startsWith(home) ? "~" + m_configPath.mid(home.size()) : m_configPath;
}

int Backend::enabledCount() const {
    int count = 0;
    for (const Screen &screen : m_screens)
        if (screen.enabled)
            ++count;
    return count;
}

QVariantMap Backend::selected() const {
    return selectedMapFor(m_selectedRow);
}

QVariantList Backend::layout() const {
    QVariantList result;
    for (int row = 0; row < m_screens.size(); ++row) {
        const Screen &screen = m_screens.at(row);
        if (!screen.enabled || !screen.mirror.isEmpty())
            continue;
        result.append(QVariantMap{
            {"row", row},
            {"number", row + 1},
            {"name", screen.name},
            {"x", screen.x},
            {"y", screen.y},
            {"w", logicalWidth(screen)},
            {"h", logicalHeight(screen)},
        });
    }
    return result;
}

QVariantMap Backend::selectedMapFor(int row) const {
    QVariantMap map;
    if (row < 0 || row >= m_screens.size())
        return map;

    const Screen &screen = m_screens.at(row);
    int resolutionIndex = -1;
    int refreshIndex = -1;
    int scaleIndex = -1;
    int mirrorIndex = 0;

    const QVariantList resolutions = resolutionsFor(screen, &resolutionIndex);
    const QVariantList refreshes = refreshesFor(screen, &refreshIndex);
    const QVariantList scales = scaleOptionsFor(screen, &scaleIndex);
    const QVariantList mirrors = mirrorOptionsFor(row, &mirrorIndex);

    int ppi = 0;
    double diagonal = 0;
    if (screen.physicalWidth > 0 && screen.physicalHeight > 0 && screen.width > 0) {
        diagonal = std::hypot(screen.physicalWidth, screen.physicalHeight) / 25.4;
        if (diagonal > 0)
            ppi = qRound(std::hypot(screen.width, screen.height) / diagonal);
        diagonal = qRound(diagonal * 10.0) / 10.0;
    }

    int mirroredBy = 0;
    for (const Screen &other : m_screens)
        if (other.enabled && other.mirror == screen.name)
            ++mirroredBy;

    map = {
        {"row", row},
        {"number", row + 1},
        {"name", screen.name},
        {"description", screen.description},
        {"label", labelFor(screen)},
        {"enabled", screen.enabled},
        {"width", screen.width},
        {"height", screen.height},
        {"refresh", screen.refresh},
        {"x", screen.x},
        {"y", screen.y},
        {"scale", screen.scale},
        {"transform", screen.transform},
        {"mirror", screen.mirror},
        {"mirrorNumber", rowForName(screen.mirror) + 1},
        {"mirroredBy", mirroredBy},
        {"vrr", screen.vrr},
        {"vrrCapable", screen.vrrCapable},
        {"colorPreset", screen.cm},
        {"hdr", isHdrPreset(screen.cm)},
        {"hdrCapable", screen.hdrCapable},
        {"tenBit", screen.tenBit},
        {"sdrBrightness", screen.sdrBrightness},
        {"sdrSaturation", screen.sdrSaturation},
        {"logicalWidth", logicalWidth(screen)},
        {"logicalHeight", logicalHeight(screen)},
        {"resolutionText", screen.width > 0 ? QStringLiteral("%1 × %2").arg(screen.width).arg(screen.height)
                                            : tr("Preferred")},
        {"refreshText", formatNumber(screen.refresh, 2) + " Hz"},
        {"modeText", screen.width > 0
                         ? QStringLiteral("%1 × %2 · %3")
                               .arg(QString::number(screen.width), QString::number(screen.height),
                                    formatNumber(screen.refresh, 2) + " Hz")
                         : tr("Preferred")},
        {"scaleText", formatNumber(screen.scale * 100.0, 0) + "%"},
        {"ppi", ppi},
        {"diagonal", diagonal},
        {"isMain", screen.enabled && screen.mirror.isEmpty() && screen.x == 0 && screen.y == 0},
        {"canDisable", !screen.enabled || enabledCount() > 1},
        {"resolutions", resolutions},
        {"resolutionIndex", resolutionIndex},
        {"refreshes", refreshes},
        {"refreshIndex", refreshIndex},
        {"scaleOptions", scales},
        {"scaleIndex", scaleIndex},
        {"mirrorOptions", mirrors},
        {"mirrorIndex", mirrorIndex},
    };
    return map;
}

QVariantList Backend::resolutionsFor(const Screen &screen, int *current) const {
    QList<QPair<int, int>> sizes;
    for (const Mode &mode : screen.modes) {
        const QPair<int, int> size{mode.width, mode.height};
        if (!sizes.contains(size))
            sizes.append(size);
    }
    if (screen.width > 0 && !sizes.contains({screen.width, screen.height}))
        sizes.append({screen.width, screen.height});

    std::sort(sizes.begin(), sizes.end(), [](const auto &a, const auto &b) {
        const qint64 areaA = qint64(a.first) * a.second;
        const qint64 areaB = qint64(b.first) * b.second;
        if (areaA != areaB)
            return areaA > areaB;
        return a.first > b.first;
    });

    QVariantList result;
    *current = -1;
    for (int i = 0; i < sizes.size(); ++i) {
        const auto &size = sizes.at(i);
        result.append(QVariantMap{
            {"width", size.first},
            {"height", size.second},
            {"label", QStringLiteral("%1 × %2").arg(size.first).arg(size.second)},
            {"index", i},
        });
        if (size.first == screen.width && size.second == screen.height)
            *current = i;
    }
    if (*current < 0 && !result.isEmpty())
        *current = 0;
    return result;
}

QVariantList Backend::refreshesFor(const Screen &screen, int *current) const {
    QList<double> rates;
    for (const Mode &mode : screen.modes) {
        if (mode.width != screen.width || mode.height != screen.height)
            continue;
        bool seen = false;
        for (double rate : rates)
            if (qAbs(rate - mode.refresh) < 0.005)
                seen = true;
        if (!seen)
            rates.append(mode.refresh);
    }
    if (screen.refresh > 0) {
        bool seen = false;
        for (double rate : rates)
            if (qAbs(rate - screen.refresh) < 0.005)
                seen = true;
        if (!seen)
            rates.append(screen.refresh);
    }
    std::sort(rates.begin(), rates.end(), std::greater<double>());

    QVariantList result;
    *current = -1;
    for (int i = 0; i < rates.size(); ++i) {
        const double rate = rates.at(i);
        result.append(QVariantMap{
            {"rate", rate},
            {"label", formatNumber(rate, 2) + " Hz"},
            {"index", i},
        });
        if (qAbs(rate - screen.refresh) < 0.01)
            *current = i;
    }
    if (*current < 0 && !result.isEmpty())
        *current = 0;
    return result;
}

QVariantList Backend::scaleOptionsFor(const Screen &screen, int *current) const {
    QList<double> values{1.0, 1.25, 1.5, 1.75, 2.0, 2.25, 2.5, 3.0};
    bool found = false;
    for (double value : values)
        if (qAbs(value - screen.scale) < 0.001)
            found = true;
    if (!found)
        values.append(screen.scale);
    std::sort(values.begin(), values.end());

    QVariantList result;
    *current = -1;
    for (int i = 0; i < values.size(); ++i) {
        const double value = values.at(i);
        result.append(QVariantMap{
            {"value", value},
            {"label", formatNumber(value * 100.0, 0) + "%"},
            {"index", i},
        });
        if (qAbs(value - screen.scale) < 0.001)
            *current = i;
    }
    return result;
}

QVariantList Backend::mirrorOptionsFor(int row, int *current) const {
    const Screen &screen = m_screens.at(row);
    QVariantList result;
    result.append(QVariantMap{
        {"name", QString()},
        {"number", 0},
        {"label", tr("None")},
        {"index", 0},
    });
    *current = 0;

    for (int other = 0; other < m_screens.size(); ++other) {
        if (other == row || !m_screens.at(other).enabled || !m_screens.at(other).mirror.isEmpty())
            continue;
        if (m_screens.at(other).name == screen.mirror) {
            result.append(QVariantMap{
                {"name", m_screens.at(other).name},
                {"number", other + 1},
                {"label", tr("Display %1 · %2").arg(other + 1).arg(labelFor(m_screens.at(other)))},
                {"index", result.size()},
            });
            *current = result.size() - 1;
        } else {
            result.append(QVariantMap{
                {"name", m_screens.at(other).name},
                {"number", other + 1},
                {"label", tr("Display %1 · %2").arg(other + 1).arg(labelFor(m_screens.at(other)))},
                {"index", result.size()},
            });
        }
    }

    // A stale mirror target should still be visible, not silently reset to
    // None while the config keeps mirroring it.
    if (!screen.mirror.isEmpty() && *current == 0) {
        result.append(QVariantMap{
            {"name", screen.mirror},
            {"number", rowForName(screen.mirror) + 1},
            {"label", tr("%1 (unavailable)").arg(screen.mirror)},
            {"index", result.size()},
        });
        *current = result.size() - 1;
    }
    return result;
}

int Backend::rowForName(const QString &name) const {
    if (name.isEmpty())
        return -1;
    for (int row = 0; row < m_screens.size(); ++row)
        if (m_screens.at(row).name == name)
            return row;
    return -1;
}

void Backend::setSelectedRow(int row) {
    if (!m_screens.isEmpty())
        row = qBound(0, row, m_screens.size() - 1);
    else
        row = 0;
    if (row == m_selectedRow)
        return;
    m_selectedRow = row;
    emit selectedRowChanged();
    emit selectedChanged();
}

bool Backend::runHyprctl(const QStringList &arguments, QByteArray *output, QByteArray *errors, int timeout) const {
    if (m_hyprctl.isEmpty())
        return false;

    QProcess process;
    process.setProgram(m_hyprctl);
    process.setArguments(arguments);
    process.start();
    if (!process.waitForStarted(3000))
        return false;
    if (!process.waitForFinished(timeout)) {
        process.kill();
        process.waitForFinished(1000);
        return false;
    }
    if (output)
        *output = process.readAllStandardOutput();
    if (errors)
        *errors = process.readAllStandardError();
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

bool Backend::refresh() {
    if (m_pending)
        return false;
    if (m_hyprctl.isEmpty()) {
        setReady(false);
        setError(tr("Hyprland is not running."));
        return false;
    }
    return loadFromLive(true);
}

bool Backend::loadFromLive(bool resetHistory) {
    const QString oldName = (m_selectedRow >= 0 && m_selectedRow < m_screens.size())
                                ? m_screens.at(m_selectedRow).name
                                : QString();

    QString error;
    const QList<Screen> screens = fetchScreens(&error);
    if (!error.isEmpty()) {
        setReady(false);
        setError(error);
        return false;
    }

    const QString detected = detectConfigFile(m_configDirectory);
    if (detected != m_configPath) {
        m_configPath = detected;
        emit configPathChanged();
    }

    beginResetModel();
    m_screens = screens;
    endResetModel();
    m_liveScreens = m_screens;

    if (resetHistory) {
        m_undo.clear();
        m_redo.clear();
        emit historyChanged();
    }

    int row = oldName.isEmpty() ? 0 : rowForName(oldName);
    if (row < 0)
        row = 0;
    if (!m_screens.isEmpty())
        row = qBound(0, row, m_screens.size() - 1);
    else
        row = 0;
    const bool selectionChanged = row != m_selectedRow;
    m_selectedRow = row;
    if (selectionChanged)
        emit selectedRowChanged();

    emit selectedChanged();
    emit layoutChanged();
    emit enabledCountChanged();
    setReady(true);
    setError({});
    updateDirty();
    return true;
}

QList<Backend::Screen> Backend::fetchScreens(QString *error) {
    QByteArray output;
    QByteArray errors;
    if (!runHyprctl({"monitors", "all", "-j"}, &output, &errors, 5000)) {
        const QString detail = QString::fromUtf8(errors).trimmed();
        *error = detail.isEmpty() ? tr("Could not read the display layout from Hyprland.")
                                  : tr("Could not read the display layout from Hyprland: %1").arg(detail);
        return {};
    }
    return parseScreens(output, error);
}

QList<Backend::Screen> Backend::parseScreens(const QByteArray &json, QString *error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        *error = tr("Hyprland returned an unreadable display layout.");
        return {};
    }

    QList<Screen> screens;
    const QJsonArray array = document.array();
    static const QRegularExpression modeExpression(QStringLiteral(R"(^(\d+)x(\d+)@([\d.]+)Hz$)"));
    for (const QJsonValue &value : array) {
        const QJsonObject object = value.toObject();
        Screen screen;
        screen.id = object.value("id").toInt();
        screen.name = object.value("name").toString();
        screen.description = object.value("description").toString();
        screen.make = object.value("make").toString();
        screen.model = object.value("model").toString();
        screen.enabled = !object.value("disabled").toBool(false);
        screen.vrr = object.value("vrr").toBool(false);
        screen.vrrCapable = object.value("hardwareDetails").toObject().value("vrrCapable").toBool(false);
        screen.width = object.value("width").toInt();
        screen.height = object.value("height").toInt();
        screen.refresh = object.value("refreshRate").toDouble();
        screen.x = object.value("x").toInt();
        screen.y = object.value("y").toInt();
        screen.scale = object.value("scale").toDouble(1.0);
        if (screen.scale <= 0)
            screen.scale = 1.0;
        screen.transform = qBound(0, object.value("transform").toInt(), 7);
        screen.mirror = object.value("mirrorOf").toString();
        if (screen.mirror == QLatin1String("none"))
            screen.mirror.clear();
        screen.cm = object.value("colorManagementPreset").toString();
        if (screen.cm.isEmpty())
            screen.cm = QStringLiteral("srgb");
        screen.tenBit = object.value("currentFormat").toString().contains("2101010");
        screen.hdrCapable = object.value("hardwareDetails").toObject().value("hdr").toBool(false);
        screen.sdrBrightness = object.value("sdrBrightness").toDouble(1.0);
        screen.sdrSaturation = object.value("sdrSaturation").toDouble(1.0);
        screen.sdrPreset = isHdrPreset(screen.cm) ? QStringLiteral("srgb") : screen.cm;
        screen.physicalWidth = object.value("physicalWidth").toInt();
        screen.physicalHeight = object.value("physicalHeight").toInt();

        const QJsonArray available = object.value("availableModes").toArray();
        for (const QJsonValue &modeValue : available) {
            const auto match = modeExpression.match(modeValue.toString());
            if (!match.hasMatch())
                continue;
            Mode mode;
            mode.width = match.captured(1).toInt();
            mode.height = match.captured(2).toInt();
            mode.refresh = match.captured(3).toDouble();
            bool duplicate = false;
            for (const Mode &existing : screen.modes)
                if (existing.width == mode.width && existing.height == mode.height
                    && qAbs(existing.refresh - mode.refresh) < 0.005)
                    duplicate = true;
            if (!duplicate)
                screen.modes.append(mode);
        }

        if (screen.width <= 0 || screen.height <= 0) {
            if (!screen.modes.isEmpty()) {
                Mode best = screen.modes.first();
                for (const Mode &mode : screen.modes)
                    if (qint64(mode.width) * mode.height > qint64(best.width) * best.height)
                        best = mode;
                screen.width = best.width;
                screen.height = best.height;
                screen.refresh = best.refresh;
            } else {
                screen.preferredOnly = true;
            }
        } else {
            bool found = false;
            for (const Mode &mode : screen.modes)
                if (mode.width == screen.width && mode.height == screen.height
                    && qAbs(mode.refresh - screen.refresh) < 0.05)
                    found = true;
            if (!found)
                screen.modes.prepend(Mode{screen.width, screen.height, screen.refresh});
        }

        if (screen.name.isEmpty())
            continue;
        screens.append(screen);
    }
    return screens;
}

QString Backend::detectConfigFile(const QString &directory) {
    const QString mainPath = directory + "/hyprland.lua";
    QFile mainFile(mainPath);
    if (mainFile.open(QIODevice::ReadOnly)) {
        const QString content = QString::fromUtf8(mainFile.readAll());
        static const QRegularExpression expression(
            QStringLiteral(R"((?:require|dofile|loadfile)\s*\(?\s*[\"']([^\"']+)[\"'])"));
        auto matches = expression.globalMatch(content);
        while (matches.hasNext()) {
            QString reference = matches.next().captured(1);
            if (!reference.contains("monitor", Qt::CaseInsensitive))
                continue;
            if (reference.startsWith("~/"))
                reference = QDir::homePath() + reference.mid(1);
            if (!reference.endsWith(".lua") && !reference.contains('/'))
                reference.replace('.', '/'), reference += ".lua";
            else if (!reference.endsWith(".lua") && reference.contains('/'))
                continue;

            QFileInfo info(reference);
            if (!info.isAbsolute())
                info = QFileInfo(QDir(directory).filePath(reference));
            if (info.exists() && info.isFile())
                return info.absoluteFilePath();
        }
    }

    const QString standard = directory + "/monitors.lua";
    if (QFileInfo::exists(standard))
        return standard;
    const QString config = directory + "/config/monitors.lua";
    if (QFileInfo::exists(config))
        return config;
    return standard;
}

bool Backend::sameLayout(const Screen &a, const Screen &b) {
    return a.name == b.name && a.enabled == b.enabled && a.width == b.width && a.height == b.height
        && qAbs(a.refresh - b.refresh) < 0.01 && a.x == b.x && a.y == b.y
        && qAbs(a.scale - b.scale) < 0.001 && a.transform == b.transform && a.mirror == b.mirror
        && a.vrr == b.vrr && a.cm == b.cm && a.tenBit == b.tenBit
        && qAbs(a.sdrBrightness - b.sdrBrightness) < 0.001
        && qAbs(a.sdrSaturation - b.sdrSaturation) < 0.001 && a.preferredOnly == b.preferredOnly;
}

bool Backend::sameLayout(const QList<Screen> &a, const QList<Screen> &b) {
    if (a.size() != b.size())
        return false;
    for (int i = 0; i < a.size(); ++i)
        if (!sameLayout(a.at(i), b.at(i)))
            return false;
    return true;
}

void Backend::updateDirty() {
    const bool dirty = !sameLayout(m_screens, m_liveScreens);
    if (dirty == m_dirty)
        return;
    m_dirty = dirty;
    emit dirtyChanged();
}

void Backend::setReady(bool ready) {
    if (ready == m_ready)
        return;
    m_ready = ready;
    emit readyChanged();
}

void Backend::setError(const QString &error) {
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

void Backend::clearError() {
    setError({});
}

// Hyprland opens new toplevels tiled. A monitor layout is a spatial tool, so
// float this window, fit it to the monitor, and center it. Failing is fine:
// the window simply stays managed the way the compositor opened it.
void Backend::pinWindow(int width, int height) {
    if (m_hyprctl.isEmpty() || width <= 0 || height <= 0)
        return;

    QByteArray output;
    if (!runHyprctl({"clients", "-j"}, &output, nullptr, 5000))
        return;

    QString address;
    const QJsonArray clients = QJsonDocument::fromJson(output).array();
    for (const QJsonValue &value : clients) {
        const QJsonObject client = value.toObject();
        if (client.value("pid").toInt() != QCoreApplication::applicationPid())
            continue;
        address = client.value("address").toString();
        break;
    }
    if (address.isEmpty())
        return;

    const QString selector = QStringLiteral("address:%1").arg(address);
    if (!runHyprctl({"dispatch", QStringLiteral("hl.dsp.window.float({ window = \"%1\", action = \"enable\" })").arg(selector)},
                    nullptr, nullptr, 5000))
        return;
    runHyprctl({"dispatch", QStringLiteral("hl.dsp.window.resize({ window = \"%1\", x = %2, y = %3 })")
                                        .arg(selector).arg(width).arg(height)},
               nullptr, nullptr, 5000);
    runHyprctl({"dispatch", QStringLiteral("hl.dsp.window.center({ window = \"%1\" })").arg(selector)},
               nullptr, nullptr, 5000);
}

void Backend::pushHistory(const QList<Screen> &state) {
    m_undo.append(state);
    if (m_undo.size() > 60)
        m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged();
}

void Backend::afterChange(int row, const QVector<int> &roles) {
    if (row >= 0 && row < m_screens.size())
        emit dataChanged(index(row), index(row), roles);
    emit selectedChanged();
    emit layoutChanged();
    emit enabledCountChanged();
    updateDirty();
}

void Backend::afterChange() {
    if (!m_screens.isEmpty())
        emit dataChanged(index(0), index(m_screens.size() - 1));
    emit selectedChanged();
    emit layoutChanged();
    emit enabledCountChanged();
    updateDirty();
}

void Backend::resetScreens(const QList<Screen> &screens) {
    beginResetModel();
    m_screens = screens;
    endResetModel();
    if (!m_screens.isEmpty())
        m_selectedRow = qBound(0, m_selectedRow, m_screens.size() - 1);
    else
        m_selectedRow = 0;
    emit selectedRowChanged();
    emit selectedChanged();
    emit layoutChanged();
    emit enabledCountChanged();
    updateDirty();
}

void Backend::restoreState(const QList<Screen> &screens) {
    beginResetModel();
    m_screens = screens;
    endResetModel();
    if (!m_screens.isEmpty())
        m_selectedRow = qBound(0, m_selectedRow, m_screens.size() - 1);
    else
        m_selectedRow = 0;
    emit selectedRowChanged();
    emit selectedChanged();
    emit layoutChanged();
    emit enabledCountChanged();
    updateDirty();
}

void Backend::setEnabled(int row, bool enabled) {
    if (row < 0 || row >= m_screens.size())
        return;
    if (m_screens.at(row).enabled == enabled)
        return;
    if (!enabled && enabledCount() <= 1) {
        setError(tr("At least one display must stay on."));
        return;
    }

    pushHistory(m_screens);
    Screen &screen = m_screens[row];
    if (enabled) {
        screen.enabled = true;
        if (!screen.mirror.isEmpty()) {
            const int target = rowForName(screen.mirror);
            if (target < 0 || !m_screens.at(target).enabled || !m_screens.at(target).mirror.isEmpty())
                screen.mirror.clear();
        }
        if ((screen.width <= 0 || screen.height <= 0) && !screen.modes.isEmpty()) {
            const Mode &mode = screen.modes.first();
            screen.width = mode.width;
            screen.height = mode.height;
            screen.refresh = mode.refresh;
        }
        if (screen.scale <= 0)
            screen.scale = 1.0;

        auto overlaps = [&]() {
            for (int other = 0; other < m_screens.size(); ++other) {
                if (other == row)
                    continue;
                const Screen &candidate = m_screens.at(other);
                if (!candidate.enabled || !candidate.mirror.isEmpty())
                    continue;
                if (screen.x < candidate.x + logicalWidth(candidate)
                    && screen.x + logicalWidth(screen) > candidate.x
                    && screen.y < candidate.y + logicalHeight(candidate)
                    && screen.y + logicalHeight(screen) > candidate.y)
                    return true;
            }
            return false;
        };
        if (overlaps()) {
            int right = 0;
            for (int other = 0; other < m_screens.size(); ++other) {
                const Screen &candidate = m_screens.at(other);
                if (other == row || !candidate.enabled || !candidate.mirror.isEmpty())
                    continue;
                right = qMax(right, candidate.x + logicalWidth(candidate));
            }
            screen.x = right;
            screen.y = 0;
        }
    } else {
        screen.enabled = false;
        for (Screen &other : m_screens)
            if (other.mirror == screen.name)
                other.mirror.clear();
    }
    setError({});
    afterChange();
}

void Backend::setResolution(int row, int width, int height) {
    if (row < 0 || row >= m_screens.size() || width <= 0 || height <= 0)
        return;
    const Screen &current = m_screens.at(row);
    if (current.width == width && current.height == height)
        return;

    double refresh = -1;
    for (const Mode &mode : current.modes) {
        if (mode.width != width || mode.height != height)
            continue;
        if (qAbs(mode.refresh - current.refresh) < 0.01) {
            refresh = mode.refresh;
            break;
        }
        if (mode.refresh > refresh)
            refresh = mode.refresh;
    }
    if (refresh < 0)
        return;

    pushHistory(m_screens);
    Screen &screen = m_screens[row];
    screen.width = width;
    screen.height = height;
    screen.refresh = refresh;
    screen.preferredOnly = false;
    setError({});
    afterChange(row, {WidthRole, HeightRole, RefreshRole, ModeTextRole, ResolutionTextRole,
                      RefreshTextRole, LogicalWidthRole, LogicalHeightRole, PpiRole});
}

void Backend::setRefreshRate(int row, double rate) {
    if (row < 0 || row >= m_screens.size())
        return;
    const Screen &current = m_screens.at(row);
    for (const Mode &mode : current.modes) {
        if (mode.width != current.width || mode.height != current.height)
            continue;
        if (qAbs(mode.refresh - rate) >= 0.01)
            continue;
        if (qAbs(current.refresh - rate) < 0.01)
            return;
        pushHistory(m_screens);
        m_screens[row].refresh = mode.refresh;
        setError({});
        afterChange(row, {RefreshRole, ModeTextRole, RefreshTextRole});
        return;
    }
}

void Backend::setScale(int row, double scale) {
    if (row < 0 || row >= m_screens.size())
        return;
    scale = qBound(0.25, scale, 4.0);
    if (qAbs(m_screens.at(row).scale - scale) < 0.001)
        return;
    pushHistory(m_screens);
    m_screens[row].scale = scale;
    setError({});
    afterChange(row, {ScaleRole, ScaleTextRole, LogicalWidthRole, LogicalHeightRole});
}

void Backend::setTransform(int row, int transform) {
    if (row < 0 || row >= m_screens.size())
        return;
    transform = qBound(0, transform, 7);
    if (m_screens.at(row).transform == transform)
        return;
    pushHistory(m_screens);
    m_screens[row].transform = transform;
    setError({});
    afterChange(row, {TransformRole, LogicalWidthRole, LogicalHeightRole});
}

void Backend::setMirror(int row, const QString &target) {
    if (row < 0 || row >= m_screens.size())
        return;
    const Screen &current = m_screens.at(row);
    if (target == current.name) {
        setError(tr("A display can't mirror itself."));
        return;
    }
    if (!current.enabled && !target.isEmpty())
        return;
    if (target.isEmpty()) {
        if (current.mirror.isEmpty())
            return;
        pushHistory(m_screens);
        m_screens[row].mirror.clear();
        setError({});
        afterChange();
        return;
    }

    const int targetRow = rowForName(target);
    if (targetRow < 0 || !m_screens.at(targetRow).enabled) {
        setError(tr("That mirror target is not available."));
        return;
    }
    if (!m_screens.at(targetRow).mirror.isEmpty()) {
        setError(tr("A mirrored display can't be used as a source."));
        return;
    }
    if (current.mirror == target)
        return;

    pushHistory(m_screens);
    m_screens[row].mirror = target;
    setError({});
    afterChange();
}

void Backend::setVrr(int row, bool enabled) {
    if (row < 0 || row >= m_screens.size())
        return;
    if (!m_screens.at(row).vrrCapable || m_screens.at(row).vrr == enabled)
        return;
    pushHistory(m_screens);
    m_screens[row].vrr = enabled;
    setError({});
    afterChange(row, {VrrRole});
}

void Backend::setColorPreset(int row, const QString &preset) {
    static const QStringList presets = {"auto", "srgb", "dcip3", "dp3", "adobe",
                                        "wide", "edid", "hdr", "hdredid"};
    if (row < 0 || row >= m_screens.size() || !presets.contains(preset))
        return;
    if (m_screens.at(row).cm == preset)
        return;

    pushHistory(m_screens);
    Screen &screen = m_screens[row];
    if (!isHdrPreset(preset))
        screen.sdrPreset = preset;
    screen.cm = preset;
    setError({});
    afterChange(row, {ColorPresetRole, HdrRole});
}

void Backend::setHdr(int row, bool enabled) {
    if (row < 0 || row >= m_screens.size())
        return;
    if (isHdrPreset(m_screens.at(row).cm) == enabled)
        return;

    pushHistory(m_screens);
    Screen &screen = m_screens[row];
    if (enabled) {
        if (!isHdrPreset(screen.cm))
            screen.sdrPreset = screen.cm.isEmpty() ? QStringLiteral("srgb") : screen.cm;
        screen.cm = QStringLiteral("hdr");
        // HDR is normally a 10-bit PQ signal, and SDR content looks grey when
        // it is tone-mapped at brightness 1.0. Use usable defaults; the user
        // can still tune both controls.
        screen.tenBit = true;
        screen.sdrBrightness = qMax(1.2, screen.sdrBrightness);
    } else {
        screen.cm = isHdrPreset(screen.sdrPreset) || screen.sdrPreset.isEmpty()
                        ? QStringLiteral("srgb") : screen.sdrPreset;
    }
    setError({});
    afterChange(row, {ColorPresetRole, HdrRole, TenBitRole, SdrBrightnessRole});
}

void Backend::resetToSdr(int row) {
    if (row < 0 || row >= m_screens.size())
        return;
    if (m_screens.at(row).cm == QLatin1String("srgb")
        && qAbs(m_screens.at(row).sdrBrightness - 1.0) < 0.001
        && qAbs(m_screens.at(row).sdrSaturation - 1.0) < 0.001)
        return;

    pushHistory(m_screens);
    Screen &screen = m_screens[row];
    screen.cm = QStringLiteral("srgb");
    screen.sdrPreset = QStringLiteral("srgb");
    screen.sdrBrightness = 1.0;
    screen.sdrSaturation = 1.0;
    setError({});
    afterChange(row, {ColorPresetRole, HdrRole, SdrBrightnessRole, SdrSaturationRole});
}

void Backend::setTenBit(int row, bool enabled) {
    if (row < 0 || row >= m_screens.size() || m_screens.at(row).tenBit == enabled)
        return;
    pushHistory(m_screens);
    m_screens[row].tenBit = enabled;
    setError({});
    afterChange(row, {TenBitRole});
}

void Backend::setSdrBrightness(int row, double value) {
    if (row < 0 || row >= m_screens.size())
        return;
    value = qBound(0.5, value, 2.0);
    if (qAbs(m_screens.at(row).sdrBrightness - value) < 0.001)
        return;
    pushHistory(m_screens);
    m_screens[row].sdrBrightness = value;
    setError({});
    afterChange(row, {SdrBrightnessRole});
}

void Backend::setSdrSaturation(int row, double value) {
    if (row < 0 || row >= m_screens.size())
        return;
    value = qBound(0.5, value, 1.5);
    if (qAbs(m_screens.at(row).sdrSaturation - value) < 0.001)
        return;
    pushHistory(m_screens);
    m_screens[row].sdrSaturation = value;
    setError({});
    afterChange(row, {SdrSaturationRole});
}

void Backend::beginDrag(int row) {
    if (row < 0 || row >= m_screens.size())
        return;
    m_dragging = true;
    m_dragRow = row;
    m_dragSnapshot = m_screens;
    m_dragChanged = false;
    m_selectedRow = row;
    emit selectedRowChanged();
    emit selectedChanged();
    emit draggingChanged();
}

void Backend::dragTo(int row, int x, int y) {
    if (!m_dragging || row != m_dragRow || row < 0 || row >= m_screens.size())
        return;
    x = qBound(-100000, x, 100000);
    y = qBound(-100000, y, 100000);
    Screen &screen = m_screens[row];
    if (screen.x == x && screen.y == y)
        return;
    screen.x = x;
    screen.y = y;
    m_dragChanged = true;
    emit dataChanged(index(row), index(row), {XRole, YRole, MainRole});
    emit selectedChanged();
    emit layoutChanged();
    updateDirty();
}

void Backend::endDrag() {
    if (!m_dragging)
        return;
    m_dragging = false;
    if (m_dragChanged)
        pushHistory(m_dragSnapshot);
    m_dragSnapshot.clear();
    m_dragRow = -1;
    emit draggingChanged();
    if (!m_screens.isEmpty())
        emit dataChanged(index(0), index(m_screens.size() - 1), {MainRole});
    emit selectedChanged();
    emit layoutChanged();
    updateDirty();
}

void Backend::makeMain(int row) {
    if (row < 0 || row >= m_screens.size())
        return;
    const Screen &screen = m_screens.at(row);
    if (!screen.enabled || (screen.x == 0 && screen.y == 0))
        return;
    pushHistory(m_screens);
    const int dx = -screen.x;
    const int dy = -screen.y;
    for (Screen &other : m_screens) {
        other.x += dx;
        other.y += dy;
    }
    setError({});
    afterChange();
}

void Backend::autoArrange() {
    QList<Screen> next = m_screens;
    int cursor = 0;
    bool changed = false;
    for (Screen &screen : next) {
        if (!screen.enabled || !screen.mirror.isEmpty())
            continue;
        if (screen.x != cursor || screen.y != 0)
            changed = true;
        screen.x = cursor;
        screen.y = 0;
        cursor += logicalWidth(screen);
    }
    if (!changed)
        return;
    pushHistory(m_screens);
    m_screens = next;
    setError({});
    afterChange();
}

void Backend::undo() {
    if (m_undo.isEmpty())
        return;
    m_redo.append(m_screens);
    const QList<Screen> state = m_undo.takeLast();
    restoreState(state);
    emit historyChanged();
}

void Backend::redo() {
    if (m_redo.isEmpty())
        return;
    m_undo.append(m_screens);
    const QList<Screen> state = m_redo.takeLast();
    restoreState(state);
    emit historyChanged();
}

bool Backend::validateLayout(QString *error) const {
    if (enabledCount() == 0) {
        *error = tr("At least one display must stay on.");
        return false;
    }
    for (const Screen &screen : m_screens) {
        if (!screen.enabled || screen.mirror.isEmpty())
            continue;
        const int target = rowForName(screen.mirror);
        if (target < 0 || target == rowForName(screen.name)) {
            *error = tr("A display can't mirror itself.");
            return false;
        }
        if (!m_screens.at(target).enabled) {
            *error = tr("That mirror target is not available.");
            return false;
        }
        if (!m_screens.at(target).mirror.isEmpty()) {
            *error = tr("A mirrored display can't be used as a source.");
            return false;
        }
    }
    return true;
}

bool Backend::reloadHyprland(QString *detail) {
    QByteArray output;
    QByteArray errors;
    if (!runHyprctl({"reload"}, &output, &errors, 20000)) {
        const QString text = QString::fromUtf8(errors).trimmed();
        *detail = text.isEmpty() ? tr("Could not reload Hyprland.")
                                 : tr("Hyprland could not reload the configuration: %1").arg(text);
        return false;
    }

    QByteArray configErrors;
    if (runHyprctl({"configerrors"}, &configErrors, nullptr, 5000)) {
        const QString text = QString::fromUtf8(configErrors).trimmed();
        if (!text.isEmpty()) {
            *detail = tr("Hyprland rejected the new layout: %1").arg(text);
            return false;
        }
    }
    return true;
}

bool Backend::writeAtomic(const QString &path, const QString &content) {
    const QFileInfo info(path);
    const bool existed = info.exists();
    const QFile::Permissions permissions = info.permissions();
    QDir().mkpath(info.absolutePath());

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    if (file.write(content.toUtf8()) < 0) {
        file.cancelWriting();
        return false;
    }
    if (!file.commit())
        return false;
    if (existed)
        QFile::setPermissions(path, permissions);
    else
        QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
    return true;
}

bool Backend::writeBackup(const QString &path) {
    const QString backup = path + ".arrange-backup";
    if (QFile::exists(backup))
        return true;
    QFile source(path);
    QFile target(backup);
    if (!source.open(QIODevice::ReadOnly) || !target.open(QIODevice::WriteOnly))
        return false;
    const bool written = target.write(source.readAll()) >= 0;
    target.flush();
    return written;
}

bool Backend::restoreConfig() {
    if (m_previousExisted)
        return writeAtomic(m_configPath, m_previousContent);
    if (QFile::exists(m_configPath))
        return QFile::remove(m_configPath);
    return true;
}

// Restore the layout that was actually live before Apply. The file on disk is
// not necessarily that layout: a user may have rearranged monitors since the
// last config reload, so reloading the old file could disable every screen.
// Writing the captured live layout first keeps the session recoverable even
// if the new configuration blanked the display.
bool Backend::restoreLiveLayout(QString *detail) {
    if (m_beforeApplyScreens.isEmpty()) {
        if (detail)
            *detail = tr("There is no previous layout to restore.");
        return false;
    }

    QString current;
    QFile file(m_configPath);
    if (file.open(QIODevice::ReadOnly))
        current = QString::fromUtf8(file.readAll());
    else
        current = m_previousContent;

    if (!writeAtomic(m_configPath, upsertBlock(current, configBlockFor(m_beforeApplyScreens)))) {
        if (detail)
            *detail = tr("Could not write %1.").arg(configPathShort());
        return false;
    }
    return reloadHyprland(detail);
}

void Backend::apply() {
    if (!m_ready || m_pending)
        return;

    QString problem;
    if (!validateLayout(&problem)) {
        setError(problem);
        return;
    }

    QString liveError;
    const QList<Screen> liveNow = fetchScreens(&liveError);
    if (!liveError.isEmpty()) {
        setError(liveError);
        return;
    }

    const QFileInfo info(m_configPath);
    const bool existed = info.exists();
    QString previous;
    if (existed) {
        QFile file(m_configPath);
        if (!file.open(QIODevice::ReadOnly)) {
            setError(tr("Could not read %1.").arg(configPathShort()));
            return;
        }
        previous = QString::fromUtf8(file.readAll());
    }

    if (existed)
        writeBackup(m_configPath);
    m_previousContent = previous;
    m_previousExisted = existed;
    m_beforeApplyScreens = liveNow;

    if (!writeAtomic(m_configPath, upsertBlock(previous, configBlock()))) {
        m_beforeApplyScreens.clear();
        setError(tr("Could not write %1.").arg(configPathShort()));
        return;
    }

    QString detail;
    if (!reloadHyprland(&detail)) {
        QString restoreError;
        if (!restoreLiveLayout(&restoreError)) {
            restoreConfig();
            reloadHyprland(&restoreError);
        }
        m_beforeApplyScreens.clear();
        setError(detail);
        return;
    }

    m_pending = true;
    m_secondsLeft = 20;
    m_countdown.start();
    m_liveScreens = m_screens;
    m_undo.clear();
    m_redo.clear();
    emit historyChanged();
    setError({});
    updateDirty();
    emit pendingChanged();
    emit secondsLeftChanged();
}

void Backend::keep() {
    if (!m_pending)
        return;
    m_countdown.stop();
    m_pending = false;
    m_secondsLeft = 0;
    m_previousContent.clear();
    m_previousExisted = false;
    m_beforeApplyScreens.clear();
    m_liveScreens = m_screens;
    emit pendingChanged();
    emit secondsLeftChanged();
    updateDirty();
    setError({});
    emit saved();
}

void Backend::revert() {
    if (!m_pending)
        return;
    m_countdown.stop();

    // Leave the managed block holding the layout that was live before Apply:
    // reloading this file again, on purpose or through Hyprland's watcher,
    // must not fall back to an older layout that could disable a screen.
    QString problem;
    if (!restoreLiveLayout(&problem)) {
        if (!restoreConfig())
            problem = tr("Could not restore the previous configuration.");
        QString detail;
        if (!reloadHyprland(&detail) && problem.isEmpty())
            problem = detail;
    }

    m_pending = false;
    m_secondsLeft = 0;
    m_previousContent.clear();
    m_previousExisted = false;
    m_beforeApplyScreens.clear();
    emit pendingChanged();
    emit secondsLeftChanged();

    loadFromLive(true);
    if (!problem.isEmpty())
        setError(problem);
}

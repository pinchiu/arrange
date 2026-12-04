#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// Owns the editable screen layout, talks to hyprctl, and writes the marked
// block in the Lua monitor config. QML only lays it out and calls these
// actions, so the risky parts (reload, revert, file writes) live in C++.
class Backend : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(bool pending READ pending NOTIFY pendingChanged)
    Q_PROPERTY(int secondsLeft READ secondsLeft NOTIFY secondsLeftChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString configPath READ configPath NOTIFY configPathChanged)
    Q_PROPERTY(QString configPathShort READ configPathShort NOTIFY configPathChanged)
    Q_PROPERTY(int selectedRow READ selectedRow WRITE setSelectedRow NOTIFY selectedRowChanged)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectedChanged)
    Q_PROPERTY(QVariantList layout READ layout NOTIFY layoutChanged)
    Q_PROPERTY(bool dragging READ dragging NOTIFY draggingChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(int enabledCount READ enabledCount NOTIFY enabledCountChanged)

public:
    enum Role {
        NameRole = Qt::UserRole + 1,
        LabelRole,
        DescriptionRole,
        NumberRole,
        EnabledRole,
        XRole,
        YRole,
        LogicalWidthRole,
        LogicalHeightRole,
        WidthRole,
        HeightRole,
        RefreshRole,
        ModeTextRole,
        ResolutionTextRole,
        RefreshTextRole,
        ScaleRole,
        ScaleTextRole,
        TransformRole,
        MirrorRole,
        MirrorNumberRole,
        MirrorCountRole,
        VrrRole,
        VrrCapableRole,
        ColorPresetRole,
        HdrRole,
        HdrCapableRole,
        TenBitRole,
        SdrBrightnessRole,
        SdrSaturationRole,
        MainRole,
        PpiRole,
        DiagonalRole,
    };

    explicit Backend(const QString &hyprctl = {}, const QString &configDirectory = {}, QObject *parent = nullptr);
    ~Backend() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool ready() const { return m_ready; }
    bool dirty() const { return m_dirty; }
    bool pending() const { return m_pending; }
    int secondsLeft() const { return m_secondsLeft; }
    QString error() const { return m_error; }
    QString configPath() const { return m_configPath; }
    QString configPathShort() const;
    int selectedRow() const { return m_selectedRow; }
    void setSelectedRow(int row);
    QVariantMap selected() const;
    QVariantList layout() const;
    bool dragging() const { return m_dragging; }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    int enabledCount() const;

    // The generated block, exposed so tests and the app can show exactly what
    // will be written.
    QString configBlock() const;
    static QString upsertBlock(const QString &content, const QString &block);

    Q_INVOKABLE bool refresh();
    Q_INVOKABLE void setEnabled(int row, bool enabled);
    Q_INVOKABLE void setResolution(int row, int width, int height);
    Q_INVOKABLE void setRefreshRate(int row, double rate);
    Q_INVOKABLE void setScale(int row, double scale);
    Q_INVOKABLE void setTransform(int row, int transform);
    Q_INVOKABLE void setMirror(int row, const QString &target);
    Q_INVOKABLE void setVrr(int row, bool enabled);
    Q_INVOKABLE void setColorPreset(int row, const QString &preset);
    Q_INVOKABLE void setHdr(int row, bool enabled);
    Q_INVOKABLE void setTenBit(int row, bool enabled);
    Q_INVOKABLE void setSdrBrightness(int row, double value);
    Q_INVOKABLE void setSdrSaturation(int row, double value);
    Q_INVOKABLE void resetToSdr(int row);

    Q_INVOKABLE void beginDrag(int row);
    Q_INVOKABLE void dragTo(int row, int x, int y);
    Q_INVOKABLE void endDrag();

    Q_INVOKABLE void makeMain(int row);
    Q_INVOKABLE void autoArrange();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();

    Q_INVOKABLE void apply();
    Q_INVOKABLE void keep();
    Q_INVOKABLE void revert();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void pinWindow(int width, int height);

signals:
    void readyChanged();
    void dirtyChanged();
    void pendingChanged();
    void secondsLeftChanged();
    void errorChanged();
    void configPathChanged();
    void selectedRowChanged();
    void selectedChanged();
    void layoutChanged();
    void draggingChanged();
    void historyChanged();
    void enabledCountChanged();
    void saved();

private:
    struct Mode {
        int width = 0;
        int height = 0;
        double refresh = 0.0;
    };

    struct Screen {
        int id = 0;
        QString name;
        QString description;
        QString make;
        QString model;
        bool enabled = true;
        bool vrr = false;
        bool vrrCapable = false;
        int width = 0;
        int height = 0;
        double refresh = 0.0;
        int x = 0;
        int y = 0;
        double scale = 1.0;
        int transform = 0;
        QString mirror;
        QString cm = "srgb";
        QString sdrPreset = "auto";
        bool tenBit = false;
        bool hdrCapable = false;
        double sdrBrightness = 1.0;
        double sdrSaturation = 1.0;
        QList<Mode> modes;
        int physicalWidth = 0;
        int physicalHeight = 0;
        bool preferredOnly = false;
    };

    bool runHyprctl(const QStringList &arguments, QByteArray *output, QByteArray *errors, int timeout) const;
    bool loadFromLive(bool resetHistory);
    QList<Screen> fetchScreens(QString *error);
    static QList<Screen> parseScreens(const QByteArray &json, QString *error);
    static QString detectConfigFile(const QString &directory);
    static QString formatNumber(double value, int decimals);
    static QString modeString(const Screen &screen);
    static QString labelFor(const Screen &screen);
    static bool isHdrPreset(const QString &preset);
    static int logicalWidth(const Screen &screen);
    static int logicalHeight(const Screen &screen);
    static bool sameLayout(const Screen &a, const Screen &b);
    static bool sameLayout(const QList<Screen> &a, const QList<Screen> &b);
    static QString escapeLua(const QString &value);
    static bool writeAtomic(const QString &path, const QString &content);
    static bool writeBackup(const QString &path);

    void resetScreens(const QList<Screen> &screens);
    void restoreState(const QList<Screen> &screens);
    void pushHistory(const QList<Screen> &state);
    void afterChange(int row, const QVector<int> &roles);
    void afterChange();
    void updateDirty();
    void setReady(bool ready);
    void setError(const QString &error);
    void clearPending();
    QString configBlockFor(const QList<Screen> &screens) const;
    bool restoreConfig();
    bool restoreLiveLayout(QString *detail);
    bool reloadHyprland(QString *detail);
    bool validateLayout(QString *error) const;

    QVariantMap selectedMapFor(int row) const;
    QVariantList resolutionsFor(const Screen &screen, int *current) const;
    QVariantList refreshesFor(const Screen &screen, int *current) const;
    QVariantList scaleOptionsFor(const Screen &screen, int *current) const;
    QVariantList mirrorOptionsFor(int row, int *current) const;
    int rowForName(const QString &name) const;

    QString m_hyprctl;
    QString m_configDirectory;
    QString m_configPath;
    QList<Screen> m_screens;
    QList<Screen> m_liveScreens;
    QList<QList<Screen>> m_undo;
    QList<QList<Screen>> m_redo;
    int m_selectedRow = 0;
    bool m_ready = false;
    bool m_dirty = false;
    bool m_pending = false;
    int m_secondsLeft = 0;
    QString m_error;
    QTimer m_countdown;
    QString m_previousContent;
    bool m_previousExisted = false;
    QList<Screen> m_beforeApplyScreens;
    bool m_dragging = false;
    int m_dragRow = -1;
    QList<Screen> m_dragSnapshot;
    bool m_dragChanged = false;
};

#pragma once

#include <QMainWindow>
#include <QProcess>
#include <QTableWidget>
#include <QTimer>
#include <QSystemTrayIcon>

class QPushButton;
class QCheckBox;
class QSpinBox;
class QLineEdit;
class QLabel;
class QHBoxLayout;
class QMenu;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void onScanClicked();
    void onStopClicked();
    void onScanFinished(int exitCode, QProcess::ExitStatus status);
    void onScanReadyRead();
    void onScanReadyError();
    void onExportClicked();
    void onExportPdf();
    void onImportSettings();
    void onAutoRefreshToggled(bool checked);
    void onRefreshIntervalChanged(int secs);
    void onFilterChanged(const QString &text);
    void onTableContextMenuRequested(const QPoint &pos);
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void onShowDeviceInventory();
    void onShowHistory();
    void onShowConsentDialog();
    void onShowSettingsDialog();
    void onGenerateReport();

private:
    QPushButton *scanButton;
    QPushButton *stopButton;
    QTableWidget *tableWidget;
    QPushButton *exportButton;
    QCheckBox *autoRefreshCheck;
    QSpinBox *intervalSpin;
    QLineEdit *filterEdit;
    QLabel *autoStatusLabel;
    QLabel *scanStatusLabel;
    QProcess *proc;
    int parseOutput(const QByteArray &output);
    QList<QStringList> parseRecords(const QByteArray &output);
    void populateTable(const QList<QStringList> &records);
    QByteArray pendingStdout;
    QByteArray pendingStderr;
    QString historyFilePath;
    bool passiveMode;
    QString nmcliPath;
    void saveHistoryFromTable();
    void ensureHistoryFile();
    bool anonymizeMAC;
    void loadSettings();
    void saveSettings();
    QString maskMac(const QString &mac) const;
    void onSaveProfile();
    void onLoadProfile();
    // secondary controls shown during/after scan
    QWidget *secondaryWidget;
    QHBoxLayout *secondaryLayout;
    QPushButton *exportPdfButton;
    QPushButton *saveProfileButton;
    QPushButton *loadProfileButton;
    QPushButton *historyButton;
    QPushButton *deviceInventoryButton;
    QPushButton *hideSecondaryButton;
    // packet capture (.pcap)
    QProcess *captureProc;
    QPushButton *capturePcapButton;
    void onStartPcapCapture();
    void onStopPcapCapture();
    // start capture for specific BSSID (button passed to toggle text)
    void onStartPcapForBssid(const QString &bssid, QPushButton *btn);
    QPushButton *activeCaptureButton;
    QTimer *captureTimeoutTimer;
    // removed test instructions label
    void onHideSecondaryClicked();
    QTimer *refreshTimer;
    QSystemTrayIcon *trayIcon;
    bool triedJsonFallback;
    int lastParseCount;
    // menus mirrored by secondary buttons
    QMenu *menuFile;
    QMenu *menuScan;
    QMenu *menuAnalysis;
    QMenu *menuTools;
    QMenu *menuReports;
    QMenu *menuSettings;
    QMenu *menuHelp;
    // (removed) replica buttons for menus
};

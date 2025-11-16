#include "mainwindow.h"

#include <QPushButton>
#include <QTableWidget>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QProcess>
#include <QMessageBox>
#include <QLabel>
#include <QCheckBox>
#include <QSpinBox>
#include <QLineEdit>
#include <QComboBox>
#include <QHBoxLayout>
#include <QTimer>
#include <QFormLayout>
#include <QDialog>
#include <QProgressBar>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QMenu>
#include <QInputDialog>
#include <QSystemTrayIcon>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QApplication>
#include <QMenuBar>
#include <QPrinter>
#include <QSettings>
#include <QAction>
#include <QDialog>
#include <QListWidget>
#include <QFormLayout>
#include <QTextEdit>
#include <QStandardPaths>
#include <QDir>
#include <QTextDocument>
#include <QClipboard>
#include <QDateTime>
#include <QFileInfo>
#include <QCheckBox>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , scanButton(new QPushButton(tr("Pokaż sieci")))
    , tableWidget(new QTableWidget)
    , exportButton(new QPushButton(tr("Eksportuj CSV")))
    , autoRefreshCheck(new QCheckBox(tr("Auto")))
    , intervalSpin(new QSpinBox)
    , filterEdit(new QLineEdit)
    , proc(new QProcess(this))
    , refreshTimer(new QTimer(this))
    , trayIcon(new QSystemTrayIcon(this))
    , triedJsonFallback(false)
    , lastParseCount(0)
{
    auto central = new QWidget;
    auto layout = new QVBoxLayout;

    auto topLayout = new QHBoxLayout;
    topLayout->addWidget(scanButton);
    topLayout->addWidget(exportButton);
    topLayout->addWidget(autoRefreshCheck);
    intervalSpin->setRange(1, 3600);
    intervalSpin->setValue(10);
    intervalSpin->setSuffix(tr(" s"));
    topLayout->addWidget(intervalSpin);
    filterEdit->setPlaceholderText(tr("Filtruj po SSID..."));
    topLayout->addWidget(filterEdit);
    autoStatusLabel = new QLabel;
    autoStatusLabel->setText("");
    autoStatusLabel->setStyleSheet("color: #207a20; font-weight: bold;");
    topLayout->addWidget(autoStatusLabel);
    stopButton = new QPushButton(tr("Stop"));
    stopButton->setEnabled(false);
    topLayout->addWidget(stopButton);
    connect(stopButton, &QPushButton::clicked, this, &MainWindow::onStopClicked);
    scanStatusLabel = new QLabel;
    scanStatusLabel->setText("");
    scanStatusLabel->setStyleSheet("color: #1e6fb3; font-weight: normal;");
    topLayout->addWidget(scanStatusLabel);
    topLayout->addStretch();
    layout->addLayout(topLayout);

    // secondary controls (hidden until a scan is started)
    secondaryWidget = new QWidget(this);
    secondaryLayout = new QHBoxLayout(secondaryWidget);
    exportPdfButton = new QPushButton(tr("Eksportuj PDF"), this);
    saveProfileButton = new QPushButton(tr("Zapisz profil..."), this);
    loadProfileButton = new QPushButton(tr("Wczytaj profil..."), this);
    historyButton = new QPushButton(tr("Historia"), this);
    deviceInventoryButton = new QPushButton(tr("Inwentarz urządzeń"), this);
    hideSecondaryButton = new QPushButton(tr("Ukryj"), this);
    // secondary action buttons (shown next to primary controls after scan)
    secondaryLayout->addWidget(exportPdfButton);
    capturePcapButton = new QPushButton(tr("Przechwyć .pcap"), this);
    secondaryLayout->addWidget(capturePcapButton);
    secondaryLayout->addWidget(saveProfileButton);
    secondaryLayout->addWidget(loadProfileButton);
    secondaryLayout->addWidget(historyButton);
    secondaryLayout->addWidget(deviceInventoryButton);
    secondaryLayout->addWidget(hideSecondaryButton);
    // (removed: developer test instruction label)
    secondaryWidget->setLayout(secondaryLayout);
    secondaryWidget->setVisible(false);
    // place secondary controls in the same top row next to primary controls
    topLayout->addWidget(secondaryWidget);

    // no replica menu buttons — keep secondary controls minimal

    tableWidget->setColumnCount(6);
    tableWidget->setHorizontalHeaderLabels({tr("SSID"), tr("BSSID"), tr("Kanał"), tr("Sygnał"), tr("Zabezpieczenia"), tr("Akcje")});
    tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableWidget->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    tableWidget->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tableWidget->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    tableWidget->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    // Make the Security column wider and allow it to stretch
    tableWidget->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    tableWidget->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    tableWidget->setSortingEnabled(true);
    // Give Security column a reasonable initial width
    tableWidget->setColumnWidth(4, 300);

    // Ensure text uses a dark color for readability over colored backgrounds
    tableWidget->setStyleSheet("QTableWidget { color: #1e1e1e; font-size: 12px; }");
    layout->addWidget(tableWidget);
    central->setLayout(layout);
    setCentralWidget(central);
    setWindowTitle(tr("Skaner Wi-Fi"));

    // Make window wider by default and increase height by 100px
    resize(1200, 700);
    setMinimumWidth(1200);

    connect(scanButton, &QPushButton::clicked, this, &MainWindow::onScanClicked);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, &MainWindow::onScanFinished);
    connect(proc, &QProcess::readyReadStandardOutput, this, &MainWindow::onScanReadyRead);
    connect(proc, &QProcess::readyReadStandardError, this, &MainWindow::onScanReadyError);
    // Additional connections for new UI elements
    connect(exportButton, &QPushButton::clicked, this, &MainWindow::onExportClicked);
    connect(autoRefreshCheck, &QCheckBox::toggled, this, &MainWindow::onAutoRefreshToggled);
    connect(intervalSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &MainWindow::onRefreshIntervalChanged);
    connect(filterEdit, &QLineEdit::textChanged, this, &MainWindow::onFilterChanged);
    connect(tableWidget, &QTableWidget::customContextMenuRequested, this, &MainWindow::onTableContextMenuRequested);
    connect(refreshTimer, &QTimer::timeout, this, &MainWindow::onScanClicked);
    // secondary controls connections
    connect(exportPdfButton, &QPushButton::clicked, this, &MainWindow::onExportPdf);
    connect(saveProfileButton, &QPushButton::clicked, this, &MainWindow::onSaveProfile);
    connect(loadProfileButton, &QPushButton::clicked, this, &MainWindow::onLoadProfile);
    connect(historyButton, &QPushButton::clicked, this, &MainWindow::onShowHistory);
    connect(deviceInventoryButton, &QPushButton::clicked, this, &MainWindow::onShowDeviceInventory);
    connect(hideSecondaryButton, &QPushButton::clicked, this, &MainWindow::onHideSecondaryClicked);
    connect(capturePcapButton, &QPushButton::clicked, this, &MainWindow::onStartPcapCapture);
    
    // Tray icon setup
    trayIcon->setIcon(QIcon::fromTheme("network-wireless"));
    QMenu *trayMenu = new QMenu(this);
    QAction *showAct = trayMenu->addAction(tr("Pokaż"));
    QAction *quitAct = trayMenu->addAction(tr("Wyjdź"));
    connect(showAct, &QAction::triggered, this, &QWidget::showNormal);
    connect(quitAct, &QAction::triggered, qApp, &QCoreApplication::quit);
    trayIcon->setContextMenu(trayMenu);
    connect(trayIcon, &QSystemTrayIcon::activated, this, &MainWindow::onTrayActivated);
    trayIcon->show();

    // initialize capture process pointer
    captureProc = new QProcess(this);
    captureTimeoutTimer = new QTimer(this);
    captureTimeoutTimer->setSingleShot(true);
    connect(captureTimeoutTimer, &QTimer::timeout, this, &MainWindow::onStopPcapCapture);
    connect(captureProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int code, QProcess::ExitStatus status){
        Q_UNUSED(code);
        Q_UNUSED(status);
        scanStatusLabel->setText(tr("Przechwytywanie zakończone"));
        if (captureTimeoutTimer->isActive()) captureTimeoutTimer->stop();
        if (activeCaptureButton) {
            activeCaptureButton->setText(tr("Przechwyć pakiety"));
            activeCaptureButton = nullptr;
        }
    });
    activeCaptureButton = nullptr;

    // initialize basic settings and history path
    nmcliPath = QStringLiteral("nmcli");
    passiveMode = false;
    anonymizeMAC = false;
    historyFilePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/qt_wifi_scanner_history.json";
    ensureHistoryFile();
    loadSettings();

    // Menu bar (store menus as members so we can mirror them with buttons)
    menuFile = menuBar()->addMenu(tr("Plik"));
    QAction *exportPdfAct = menuFile->addAction(tr("Eksportuj PDF..."));
    connect(exportPdfAct, &QAction::triggered, this, &MainWindow::onExportPdf);
    QAction *importAct = menuFile->addAction(tr("Import ustawień..."));
    connect(importAct, &QAction::triggered, this, &MainWindow::onImportSettings);
    menuFile->addAction(tr("Zapisz profil..."), this, &MainWindow::onSaveProfile);
    menuFile->addAction(tr("Wczytaj profil..."), this, &MainWindow::onLoadProfile);
    menuFile->addSeparator();
    menuFile->addAction(tr("Wyjdź"), qApp, &QCoreApplication::quit);

    menuScan = menuBar()->addMenu(tr("Skan"));
    menuScan->addAction(tr("Pokaż sieci"), this, &MainWindow::onScanClicked);
    menuScan->addAction(tr("Stop"), this, &MainWindow::onStopClicked);
    menuScan->addAction(tr("Harmonogram"), this, &MainWindow::onShowSettingsDialog);
    QAction *passiveAct = menuScan->addAction(tr("Tryb pasywny"));
    passiveAct->setCheckable(true);
    connect(passiveAct, &QAction::toggled, [this](bool checked){ passiveMode = checked; scanStatusLabel->setText(checked ? tr("Tryb pasywny: ON") : tr("Tryb pasywny: OFF")); });

    menuAnalysis = menuBar()->addMenu(tr("Analiza"));
    menuAnalysis->addAction(tr("Lista urządzeń"), this, &MainWindow::onShowDeviceInventory);
    menuAnalysis->addAction(tr("Topologia kanałów / Heatmapa"), this, &MainWindow::onShowDeviceInventory);
    menuAnalysis->addAction(tr("Wykrywanie Rogue AP"), this, &MainWindow::onShowDeviceInventory);
    menuAnalysis->addAction(tr("Historia skanów"), this, &MainWindow::onShowHistory);

    menuTools = menuBar()->addMenu(tr("Narzędzia"));
    menuTools->addAction(tr("Portfel zgód / Checklista"), this, &MainWindow::onShowConsentDialog);
    menuTools->addAction(tr("Audyt konfiguracji"), this, &MainWindow::onShowDeviceInventory);
    menuTools->addAction(tr("Eksport logów"), this, &MainWindow::onExportClicked);

    menuReports = menuBar()->addMenu(tr("Raporty"));
    menuReports->addAction(tr("Generuj raport (PDF/HTML)"), this, &MainWindow::onGenerateReport);
    menuReports->addAction(tr("Eksport CSV"), this, &MainWindow::onExportClicked);

    menuSettings = menuBar()->addMenu(tr("Ustawienia"));
    menuSettings->addAction(tr("Ustawienia aplikacji"), this, &MainWindow::onShowSettingsDialog);

    menuHelp = menuBar()->addMenu(tr("Pomoc"));
    menuHelp->addAction(tr("Prawo i zgoda"), this, &MainWindow::onShowConsentDialog);
    menuHelp->addAction(tr("Dokumentacja"), [](){ QMessageBox::information(nullptr, QObject::tr("Dokumentacja"), QObject::tr("Zajrzyj do README lub dokumentacji aplikacji.")); });
    menuHelp->addAction(tr("O aplikacji"), [](){ QMessageBox::information(nullptr, QObject::tr("O aplikacji"), QObject::tr("Skaner Wi‑Fi — wersja testowa")); });

    // initialize auto-status (checkbox may be unchecked by default)
    onAutoRefreshToggled(autoRefreshCheck->isChecked());
}

void MainWindow::onHideSecondaryClicked()
{
    if (secondaryWidget)
        secondaryWidget->setVisible(false);
}

void MainWindow::onScanClicked()
{
    // Don't clear the current table while scanning — buffer output and update only when finished
    // Use nmcli to list Wi-Fi networks. Requires NetworkManager to be present.
    QString program = "nmcli";
    // Use terse format by default (widely supported).
    triedJsonFallback = true; // mark as already using fallback so we don't retry JSON
    QStringList args = {"-t", "-f", "SSID,BSSID,CHAN,SIGNAL,SECURITY", "device", "wifi", "list", "--rescan", "yes"};

    pendingStdout.clear();
    pendingStderr.clear();
    proc->start(program, args);
    if (!proc->waitForStarted(3000)) {
        scanStatusLabel->setText(tr("Błąd: nie można uruchomić 'nmcli'."));
        stopButton->setEnabled(false);
    } else {
        stopButton->setEnabled(true);
        if (secondaryWidget)
            secondaryWidget->setVisible(true);
    }
}

void MainWindow::onScanReadyRead()
{
    // Buffer stdout; parse when process finishes to avoid flicker
    QByteArray out = proc->readAllStandardOutput();
    if (!out.isEmpty()) pendingStdout.append(out);
}

void MainWindow::onScanReadyError()
{
    QByteArray err = proc->readAllStandardError();
    if (err.isEmpty()) return;
    pendingStderr.append(err);
    QString serr = QString::fromUtf8(pendingStderr).trimmed();
    // If nmcli reports that 'json' is not a valid parameter, retry with terse format
    if (!triedJsonFallback && serr.contains("json", Qt::CaseInsensitive)) {
        triedJsonFallback = true;
        proc->kill();
        pendingStdout.clear();
        pendingStderr.clear();
        QStringList fallbackArgs = {"-t", "-f", "SSID,BSSID,CHAN,SIGNAL,SECURITY", "device", "wifi", "list", "--rescan", "yes"};
        proc->start("nmcli", fallbackArgs);
        scanStatusLabel->setText(tr("Skanowanie (fallback)..."));
        return;
    }

    // show stderr as a brief status but keep previous results visible
    scanStatusLabel->setText(tr("Błąd skanowania: ") + serr);
    scanStatusLabel->setStyleSheet("color: #a00000; font-weight: bold;");
    stopButton->setEnabled(false);
}

void MainWindow::onScanFinished(int /*exitCode*/, QProcess::ExitStatus /*status*/)
{
    // Parse buffered output and update table only when we have complete results
    // scanning finished — disable Stop button
    stopButton->setEnabled(false);
    if (lastParseCount > 0) {
        scanStatusLabel->setText("");
        return;
    }

    QByteArray out = pendingStdout;
    QByteArray err = pendingStderr;
    if (!out.isEmpty()) {
        // Replace table only on success: clear first, then parse into it
        tableWidget->setRowCount(0);
        int added = parseOutput(out);
        if (added > 0) {
            lastParseCount = added;
            scanStatusLabel->setText("");
            scanStatusLabel->setStyleSheet("color: #1e6fb3; font-weight: normal;");
            // save history snapshot of the table
            saveHistoryFromTable();
            return;
        }
        // fall through to show message if nothing parsed
    }
    if (!err.isEmpty()) {
        QString serr = QString::fromUtf8(err).trimmed();
        // If nmcli reports that 'json' is not a valid parameter, we may have already retried.
        if (!triedJsonFallback && serr.contains("json", Qt::CaseInsensitive)) {
            triedJsonFallback = true;
            QStringList fallbackArgs = {"-t", "-f", "SSID,BSSID,CHAN,SIGNAL,SECURITY", "device", "wifi", "list", "--rescan", "yes"};
            proc->start("nmcli", fallbackArgs);
            return;
        }
        // show stderr as a brief status but keep previous results visible
        scanStatusLabel->setText(tr("Błąd skanowania: ") + serr);
        scanStatusLabel->setStyleSheet("color: #a00000; font-weight: bold;");
        return;
    }

    // If we got here, there was no stdout and no stderr — keep previous table and show brief status
    scanStatusLabel->setText(tr("Brak danych zwróconych przez 'nmcli'."));
    scanStatusLabel->setStyleSheet("color: #a00000; font-weight: bold;");
}

int MainWindow::parseOutput(const QByteArray &output)
{
    // Try to parse JSON output from nmcli for robust parsing
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(output, &err);
    if (err.error == QJsonParseError::NoError && doc.isArray()) {
        QJsonArray arr = doc.array();

        // clear placeholder
        if (tableWidget->rowCount() == 1) {
            auto first = tableWidget->item(0,0);
            if (first && first->text() == tr("Skanowanie..."))
                tableWidget->setRowCount(0);
        }

        int added = 0;
        for (const QJsonValue &val : arr) {
            if (!val.isObject()) continue;
            QJsonObject obj = val.toObject();

            // helper to read string from a few possible keys
            auto getStr = [&](const QStringList &keys) -> QString {
                for (const QString &k : keys) if (obj.contains(k)) return obj.value(k).toString();
                return QString();
            };

            QString ssid = getStr({"ssid", "SSID"});
            QString bssid = getStr({"bssid", "BSSID"});
            QString chan = getStr({"chan", "CHANNEL", "frequency"});
            QString signal = getStr({"signal", "SIGNAL"});
            QString security = getStr({"security", "SECURITY"});

            if (ssid.isEmpty()) ssid = tr("<Ukryta sieć>");
            int sigVal = signal.toInt();

            int row = tableWidget->rowCount();
            tableWidget->insertRow(row);

            auto ssidItem = new QTableWidgetItem(ssid);
            auto bssidItem = new QTableWidgetItem(bssid);
            auto chanItem = new QTableWidgetItem(chan);
            auto secItem = new QTableWidgetItem(security.isEmpty() ? tr("brak") : security);

            // progress bar for signal
            QProgressBar *pb = new QProgressBar;
            pb->setRange(0, 100);
            pb->setValue(sigVal);
            pb->setTextVisible(true);

            // color background by signal strength
            QColor bg;
            if (sigVal >= 75) bg = QColor(200, 255, 200);
            else if (sigVal >= 50) bg = QColor(255, 255, 200);
            else if (sigVal >= 25) bg = QColor(255, 230, 200);
            else bg = QColor(255, 200, 200);

            ssidItem->setBackground(bg);
            bssidItem->setBackground(bg);
            chanItem->setBackground(bg);
            secItem->setBackground(bg);
            QColor dark(30,30,30);
            ssidItem->setForeground(QBrush(dark));
            bssidItem->setForeground(QBrush(dark));
            chanItem->setForeground(QBrush(dark));
            secItem->setForeground(QBrush(dark));

            tableWidget->setItem(row, 0, ssidItem);
            tableWidget->setItem(row, 1, bssidItem);
            tableWidget->setItem(row, 2, chanItem);
            tableWidget->setCellWidget(row, 3, pb);
            tableWidget->setItem(row, 4, secItem);
            // per-row capture button
            QPushButton *capBtn = new QPushButton(tr("Przechwyć pakiety"));
            connect(capBtn, &QPushButton::clicked, this, [this, bssid, capBtn](){ this->onStartPcapForBssid(bssid, capBtn); });
            tableWidget->setCellWidget(row, 5, capBtn);
            ++added;
        }
        lastParseCount = added;
        return added;
    }

    // Fallback: parse old terse ':' format (best-effort)
    const auto text = QString::fromUtf8(output);
    const auto lines = text.split('\n', Qt::SkipEmptyParts);

    // helper: split on ':' but ignore escaped '\:' sequences and unescape them
    auto splitEscaped = [](const QString &s) {
        QString cur;
        QVector<QString> parts;
        for (int i = 0; i < s.size(); ++i) {
            QChar c = s.at(i);
            if (c == '\\' && i+1 < s.size()) {
                // append next char literally (unescape)
                cur.append(s.at(i+1));
                ++i;
            } else if (c == ':') {
                parts.append(cur);
                cur.clear();
            } else {
                cur.append(c);
            }
        }
        parts.append(cur);
        return parts;
    };
    if (tableWidget->rowCount() == 1) {
        auto first = tableWidget->item(0,0);
        if (first && first->text() == tr("Skanowanie..."))
            tableWidget->setRowCount(0);
    }

    int added = 0;
    for (const QString &line : lines) {
        auto parts = splitEscaped(line);
        if (parts.size() >= 5) {
            QString ssid = parts.value(0);
            QString bssid = parts.value(1);
            QString chan = parts.value(2);
            QString signal = parts.value(3);
            QString security = parts.value(4);
            if (ssid.isEmpty()) ssid = tr("<Ukryta sieć>");
            int sigVal = signal.toInt();

            int row = tableWidget->rowCount();
            tableWidget->insertRow(row);
            auto ssidItem = new QTableWidgetItem(ssid);
            auto bssidItem = new QTableWidgetItem(bssid);
            auto chanItem = new QTableWidgetItem(chan);
            auto secItem = new QTableWidgetItem(security.isEmpty() ? tr("brak") : security);
            QProgressBar *pb = new QProgressBar;
            pb->setRange(0,100);
            pb->setValue(sigVal);

            QColor bg;
            if (sigVal >= 75) bg = QColor(200, 255, 200);
            else if (sigVal >= 50) bg = QColor(255, 255, 200);
            else if (sigVal >= 25) bg = QColor(255, 230, 200);
            else bg = QColor(255, 200, 200);

            ssidItem->setBackground(bg);
            bssidItem->setBackground(bg);
            chanItem->setBackground(bg);
            secItem->setBackground(bg);
            QColor dark(30,30,30);
            ssidItem->setForeground(QBrush(dark));
            bssidItem->setForeground(QBrush(dark));
            chanItem->setForeground(QBrush(dark));
            secItem->setForeground(QBrush(dark));

            tableWidget->setItem(row, 0, ssidItem);
            tableWidget->setItem(row, 1, bssidItem);
            tableWidget->setItem(row, 2, chanItem);
            tableWidget->setCellWidget(row, 3, pb);
            tableWidget->setItem(row, 4, secItem);
            // per-row capture button
            QPushButton *capBtn = new QPushButton(tr("Przechwyć pakiety"));
            connect(capBtn, &QPushButton::clicked, this, [this, bssid, capBtn](){ this->onStartPcapForBssid(bssid, capBtn); });
            tableWidget->setCellWidget(row, 5, capBtn);
            ++added;
            continue;
        }

        // fallback to previous heuristic if not enough parts
        QStringList parts2 = line.split(':');
        if (parts2.size() < 3) continue;
        QString security = parts2.takeLast();
        QString signal = parts2.takeLast();
        QString ssid = parts2.join(':');
        if (ssid.isEmpty()) ssid = tr("<Ukryta sieć>");
        int sigVal = signal.toInt();

        int row = tableWidget->rowCount();
        tableWidget->insertRow(row);
        auto ssidItem = new QTableWidgetItem(ssid);
        auto bssidItem = new QTableWidgetItem("");
        auto chanItem = new QTableWidgetItem("");
        auto secItem = new QTableWidgetItem(security.isEmpty() ? tr("brak") : security);
        QProgressBar *pb = new QProgressBar;
        pb->setRange(0,100);
        pb->setValue(sigVal);

        QColor bg;
        if (sigVal >= 75) bg = QColor(200, 255, 200);
        else if (sigVal >= 50) bg = QColor(255, 255, 200);
        else if (sigVal >= 25) bg = QColor(255, 230, 200);
        else bg = QColor(255, 200, 200);

        ssidItem->setBackground(bg);
        bssidItem->setBackground(bg);
        chanItem->setBackground(bg);
        secItem->setBackground(bg);
        QColor dark(30,30,30);
        ssidItem->setForeground(QBrush(dark));
        bssidItem->setForeground(QBrush(dark));
        chanItem->setForeground(QBrush(dark));
        secItem->setForeground(QBrush(dark));

        tableWidget->setItem(row, 0, ssidItem);
        tableWidget->setItem(row, 1, bssidItem);
        tableWidget->setItem(row, 2, chanItem);
        tableWidget->setCellWidget(row, 3, pb);
        tableWidget->setItem(row, 4, secItem);
        ++added;
    }
    lastParseCount = added;
    return added;
}

void MainWindow::onExportClicked()
{
    QString path = QFileDialog::getSaveFileName(this, tr("Eksportuj CSV"), QString(), "CSV (*.csv)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Błąd"), tr("Nie można otworzyć pliku do zapisu."));
        return;
    }
    QTextStream out(&f);
    out << "SSID,BSSID,Channel,Signal,Security\n";
    auto esc = [&](const QString &s){ QString r = s; r.replace('"', '"'); r.replace("\"", "\"\""); return r; };
    for (int r=0; r<tableWidget->rowCount(); ++r) {
        auto ssid = tableWidget->item(r,0) ? tableWidget->item(r,0)->text() : QString();
        auto bssid = tableWidget->item(r,1) ? tableWidget->item(r,1)->text() : QString();
        if (anonymizeMAC && !bssid.isEmpty()) bssid = maskMac(bssid);
        auto chan = tableWidget->item(r,2) ? tableWidget->item(r,2)->text() : QString();
        QString signal;
        QWidget *w = tableWidget->cellWidget(r,3);
        if (w) {
            QProgressBar *pb = qobject_cast<QProgressBar*>(w);
            if (pb) signal = QString::number(pb->value());
        }
        auto sec = tableWidget->item(r,4) ? tableWidget->item(r,4)->text() : QString();
        auto escStr = [&](const QString &s){ QString r = s; r.replace("\"", "\"\""); return r; };
        out << '"' << escStr(ssid) << '"' << ','
            << '"' << escStr(bssid) << '"' << ','
            << '"' << escStr(chan) << '"' << ','
            << '"' << signal << '"' << ','
            << '"' << escStr(sec) << '"' << "\n";
    }
    f.close();
}

void MainWindow::onAutoRefreshToggled(bool checked)
{
    if (checked) {
        refreshTimer->start(intervalSpin->value()*1000);
        autoStatusLabel->setText(QString::fromUtf8("✔"));
        autoStatusLabel->setStyleSheet("color: #207a20; font-weight: bold;");
        autoStatusLabel->setToolTip(tr("Auto odświeżanie: włączone"));
    } else {
        refreshTimer->stop();
        autoStatusLabel->setText(QString::fromUtf8("✖"));
        autoStatusLabel->setStyleSheet("color: #888888; font-weight: normal;");
        autoStatusLabel->setToolTip(tr("Auto odświeżanie: wyłączone"));
    }
}

void MainWindow::onRefreshIntervalChanged(int secs)
{
    if (autoRefreshCheck->isChecked()) {
        refreshTimer->start(secs*1000);
    }
}

void MainWindow::onFilterChanged(const QString &text)
{
    for (int r=0; r<tableWidget->rowCount(); ++r) {
        bool visible = true;
        auto it = tableWidget->item(r,0);
        if (it) {
            visible = it->text().contains(text, Qt::CaseInsensitive);
        }
        tableWidget->setRowHidden(r, !visible);
    }
}

void MainWindow::onTableContextMenuRequested(const QPoint &pos)
{
    QModelIndex idx = tableWidget->indexAt(pos);
    if (!idx.isValid()) return;
    QMenu m(this);
    QAction *copyAct = m.addAction(tr("Kopiuj SSID"));
    QAction *copyB = m.addAction(tr("Kopiuj BSSID"));
    QAction *capAct = m.addAction(tr("Przechwyć .pcap"));
    QAction *connectAct = m.addAction(tr("Połącz"));
    QAction *sel = m.exec(tableWidget->viewport()->mapToGlobal(pos));
    int row = idx.row();
    if (sel == copyAct) {
        QString ssid = tableWidget->item(row,0)->text();
        QApplication::clipboard()->setText(ssid);
    } else if (sel == copyB) {
        QString bssid = tableWidget->item(row,1)->text();
        QApplication::clipboard()->setText(bssid);
    } else if (sel == connectAct) {
        QString ssid = tableWidget->item(row,0)->text();
        bool ok;
        QString pwd = QInputDialog::getText(this, tr("Hasło"), tr("Hasło do %1:").arg(ssid), QLineEdit::Password, QString(), &ok);
        if (ok) {
            QString program = "nmcli";
            QStringList args;
            if (pwd.isEmpty()) args = QStringList() << "device" << "wifi" << "connect" << ssid;
            else args = QStringList() << "device" << "wifi" << "connect" << ssid << "password" << pwd;
            QProcess p;
            p.start(program, args);
            if (!p.waitForFinished(15000)) {
                QMessageBox::warning(this, tr("Błąd"), tr("Połączenie nie powiodło się (timeout)."));
            } else {
                QString out = p.readAllStandardOutput();
                QString err = p.readAllStandardError();
                if (!err.isEmpty()) QMessageBox::warning(this, tr("Wynik"), err);
                else QMessageBox::information(this, tr("Wynik"), out);
            }
        }
    }
    if (sel == capAct) {
        QString bssid = tableWidget->item(row,1) ? tableWidget->item(row,1)->text() : QString();
        if (bssid.isEmpty()) {
            QMessageBox::warning(this, tr("Błąd"), tr("Brak BSSID w wybranym wierszu."));
            return;
        }
        // try to use per-row button if present
        QWidget *w = tableWidget->cellWidget(row,5);
        QPushButton *btn = qobject_cast<QPushButton*>(w);
        onStartPcapForBssid(bssid, btn);
    }
}

void MainWindow::onTrayActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::Trigger) {
        if (isVisible()) hide(); else showNormal();
    }
}

void MainWindow::onStopClicked()
{
    if (proc->state() != QProcess::NotRunning) {
        proc->kill();
        proc->waitForFinished(2000);
    }
    pendingStdout.clear();
    pendingStderr.clear();
    scanStatusLabel->setText(tr("Skanowanie przerwane"));
    scanStatusLabel->setStyleSheet("color: #a00000; font-weight: bold;");
    stopButton->setEnabled(false);
}

void MainWindow::onStartPcapCapture()
{
    if (captureProc->state() != QProcess::NotRunning) {
        // if global capture button is active, stop; otherwise ask
        if (activeCaptureButton == capturePcapButton) {
            onStopPcapCapture();
            return;
        } else {
            auto res = QMessageBox::question(this, tr("Przechwytywanie"), tr("Inne przechwytywanie jest w toku. Zatrzymać je i rozpocząć nowe?"));
            if (res != QMessageBox::Yes) return;
            onStopPcapCapture();
        }
    }
    // try to get selected BSSID from table
    QString bssid;
    auto sel = tableWidget->selectedItems();
    if (!sel.isEmpty()) {
        int row = sel.first()->row();
        if (tableWidget->item(row,1)) bssid = tableWidget->item(row,1)->text();
    }
    if (bssid.isEmpty()) {
        bool ok;
        bssid = QInputDialog::getText(this, tr("BSSID"), tr("Wprowadź BSSID do przechwytywania (AA:BB:...):"), QLineEdit::Normal, QString(), &ok);
        if (!ok || bssid.isEmpty()) return;
    }
    QString path = QFileDialog::getSaveFileName(this, tr("Zapisz plik pcap"), QString(), "PCAP (*.pcap)");
    if (path.isEmpty()) return;
    bool ok;
    QString iface = QInputDialog::getText(this, tr("Interfejs"), tr("Nazwa interfejsu (np. wlan0 w trybie monitor):"), QLineEdit::Normal, QStringLiteral("wlan0"), &ok);
    if (!ok || iface.isEmpty()) return;

    QString filt = QString("ether host %1").arg(bssid);
    QStringList args = {"-i", iface, "-w", path, filt};
    captureProc->start("tcpdump", args);
    if (!captureProc->waitForStarted(3000)) {
        QMessageBox::warning(this, tr("Błąd"), tr("Nie można uruchomić tcpdump. Upewnij się, że masz uprawnienia i tcpdump jest zainstalowany."));
        return;
    }
    scanStatusLabel->setText(tr("Przechwytywanie..."));
    if (capturePcapButton) {
        capturePcapButton->setText(tr("Zatrzymaj .pcap"));
        activeCaptureButton = capturePcapButton;
    }
}

void MainWindow::onStopPcapCapture()
{
    if (captureProc->state() != QProcess::NotRunning) {
        captureProc->kill();
        captureProc->waitForFinished(2000);
    }
    scanStatusLabel->setText(tr("Przechwytywanie zatrzymane"));
    if (activeCaptureButton) {
        activeCaptureButton->setText(tr("Przechwyć pakiety"));
        activeCaptureButton = nullptr;
    } else if (capturePcapButton) {
        capturePcapButton->setText(tr("Przechwyć .pcap"));
    }
}

void MainWindow::onStartPcapForBssid(const QString &bssid, QPushButton *btn)
{
    if (captureProc->state() != QProcess::NotRunning) {
        // if same button toggled, stop capture
        if (activeCaptureButton == btn) {
            onStopPcapCapture();
            return;
        }
        // ask user whether to stop current capture and start new
        auto res = QMessageBox::question(this, tr("Przechwytywanie"), tr("Inne przechwytywanie jest w toku. Zatrzymać i rozpocząć nowe?"));
        if (res != QMessageBox::Yes) return;
        onStopPcapCapture();
    }

    // Dialog to configure capture: interface, filename, sudo/pkexec, timeout, size
    QDialog d(this);
    d.setWindowTitle(tr("Przechwytywanie pakietów"));
    QFormLayout *f = new QFormLayout(&d);
    QComboBox *ifaceCombo = new QComboBox(&d);
    // populate interfaces by reading /sys/class/net (avoid QtNetwork dependency)
    QDir netdir("/sys/class/net");
    QStringList netifs = netdir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &name : netifs) {
        if (name == "lo") continue;
        QString state;
        QFile fState(QString("/sys/class/net/%1/operstate").arg(name));
        if (fState.open(QIODevice::ReadOnly)) { state = QString::fromUtf8(fState.readAll()).trimmed(); fState.close(); }
        if (state != "up") continue;
        ifaceCombo->addItem(name);
    }
    if (ifaceCombo->count() == 0) ifaceCombo->addItem(QStringLiteral("wlan0"));

    // default filename based on SSID/BSSID/timestamp
    // find ssid for this bssid if present in table
    QString ssidSanitized;
    for (int r=0; r<tableWidget->rowCount(); ++r) {
        auto it = tableWidget->item(r,1);
        if (it && it->text() == bssid) {
            auto ss = tableWidget->item(r,0);
            if (ss) ssidSanitized = ss->text();
            break;
        }
    }
    QString fname = ssidSanitized;
    // try to use provided bssid and timestamp
    QString b = bssid;
    b.replace(':', "");
    QString ts = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    QString defName = QString("%1_%2_%3.pcap").arg(ssidSanitized.isEmpty() ? QStringLiteral("capture") : ssidSanitized, b, ts);
    QLineEdit *fileEdit = new QLineEdit(defName, &d);
    QSpinBox *timeoutSpin = new QSpinBox(&d); timeoutSpin->setRange(0, 86400); timeoutSpin->setValue(0);
    QSpinBox *sizeSpin = new QSpinBox(&d); sizeSpin->setRange(0, 10240); sizeSpin->setValue(0);
    sizeSpin->setSuffix(" MB");
    QCheckBox *useSudo = new QCheckBox(tr("Uruchom z uprawnieniami (pkexec/sudo)"), &d);
    QPushButton *ok = new QPushButton(tr("Uruchom"), &d);
    QPushButton *cancel = new QPushButton(tr("Anuluj"), &d);
    QHBoxLayout *h = new QHBoxLayout; h->addWidget(ok); h->addWidget(cancel);

    f->addRow(tr("Interfejs"), ifaceCombo);
    f->addRow(tr("Plik docelowy"), fileEdit);
    f->addRow(tr("Czas (s, 0 = bez limitu)"), timeoutSpin);
    f->addRow(tr("Maks rozmiar pliku (MB, 0 = bez limitu)"), sizeSpin);
    f->addRow(useSudo);
    f->addRow(h);

    connect(ok, &QPushButton::clicked, &d, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);

    if (d.exec() != QDialog::Accepted) return;

    QString path = fileEdit->text();
    if (path.isEmpty()) return;
    // if relative path, make absolute in cwd
    if (!path.startsWith('/')) path = QDir::current().filePath(path);

    QString iface = ifaceCombo->currentText();
    int timeoutSec = timeoutSpin->value();
    int maxSizeMB = sizeSpin->value();
    bool needPriv = useSudo->isChecked();

    // build args
    QStringList args;
    if (needPriv) {
        // prefer pkexec if available
        QString pk = QStandardPaths::findExecutable("pkexec");
        if (!pk.isEmpty()) {
            // program will be pkexec, first arg is tcpdump
            // we'll start pkexec with tcpdump and its args
        }
    }

    // tcpdump args
    QStringList tcpArgs;
    tcpArgs << "-i" << iface << "-w" << path;
    if (maxSizeMB > 0) tcpArgs << "-C" << QString::number(maxSizeMB);
    tcpArgs << QString("ether host %1").arg(bssid);

    QString program;
    QStringList finalArgs;
    QString pkexecPath = QStandardPaths::findExecutable(QStringLiteral("pkexec"));
    if (needPriv && !pkexecPath.isEmpty()) {
        program = pkexecPath;
        finalArgs << QStringLiteral("tcpdump");
        finalArgs << tcpArgs;
    } else if (needPriv) {
        // fallback to sudo
        program = QStringLiteral("sudo");
        finalArgs << QStringLiteral("tcpdump");
        finalArgs << tcpArgs;
    } else {
        program = QStringLiteral("tcpdump");
        finalArgs = tcpArgs;
    }

    captureProc->start(program, finalArgs);
    if (!captureProc->waitForStarted(3000)) {
        QMessageBox::warning(this, tr("Błąd"), tr("Nie można uruchomić tcpdump (lub pkexec/sudo). Upewnij się, że polecenia są dostępne i masz uprawnienia."));
        return;
    }
    scanStatusLabel->setText(tr("Przechwytywanie..."));
    if (btn) {
        btn->setText(tr("Zatrzymaj .pcap"));
        activeCaptureButton = btn;
    }
    if (timeoutSec > 0) captureTimeoutTimer->start(timeoutSec*1000);
}

void MainWindow::onExportPdf()
{
    QString path = QFileDialog::getSaveFileName(this, tr("Zapisz PDF"), QString(), "PDF (*.pdf);;HTML (*.html)");
    if (path.isEmpty()) return;
    // generate simple HTML from current table
    QString html = "<html><body><h1>Raport skanów</h1><table border=1 cellpadding=4 cellspacing=0>";
    html += "<tr><th>SSID</th><th>BSSID</th><th>Kanał</th><th>Sygnał</th><th>Zabezpieczenia</th></tr>";
    for (int r=0; r<tableWidget->rowCount(); ++r) {
        html += "<tr>";
        for (int c=0; c<tableWidget->columnCount(); ++c) {
            QString cell;
            if (c==3) {
                QWidget *w = tableWidget->cellWidget(r,c);
                if (w) {
                    QProgressBar *pb = qobject_cast<QProgressBar*>(w);
                    if (pb) cell = QString::number(pb->value());
                }
            } else if (tableWidget->item(r,c)) cell = tableWidget->item(r,c)->text();
            // anonymize BSSID if requested
            if (anonymizeMAC && c==1 && !cell.isEmpty()) cell = maskMac(cell);
            html += "<td>" + cell.toHtmlEscaped() + "</td>";
        }
        html += "</tr>";
    }
    html += "</table></body></html>";

    if (path.endsWith(".html", Qt::CaseInsensitive) || path.endsWith(".htm", Qt::CaseInsensitive)) {
        QFile f(path);
        if (f.open(QIODevice::WriteOnly|QIODevice::Text)) {
            f.write(html.toUtf8());
            f.close();
        }
        return;
    }
    // native PDF export via QPrinter
    if (path.endsWith(".pdf", Qt::CaseInsensitive)) {
        QPrinter printer(QPrinter::HighResolution);
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(path);
        QTextDocument doc;
        doc.setHtml(html);
        doc.print(&printer);
        QMessageBox::information(this, tr("Zapisane"), tr("Zapisano PDF: %1").arg(path));
        return;
    }
}

void MainWindow::onImportSettings()
{
    QString path = QFileDialog::getOpenFileName(this, tr("Importuj ustawienia"), QString(), "JSON (*.json)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this, tr("Błąd"), tr("Nie można otworzyć pliku.")); return; }
    QByteArray data = f.readAll();
    f.close();
    QJsonParseError perr;
    QJsonDocument doc = QJsonDocument::fromJson(data, &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) { QMessageBox::warning(this, tr("Błąd"), tr("Nieprawidłowy plik ustawień.")); return; }
    QJsonObject obj = doc.object();
    if (obj.contains("autoRefresh")) {
        bool a = obj.value("autoRefresh").toBool();
        autoRefreshCheck->setChecked(a);
    }
    if (obj.contains("interval")) intervalSpin->setValue(obj.value("interval").toInt());
    if (obj.contains("passiveMode")) passiveMode = obj.value("passiveMode").toBool();
    if (obj.contains("nmcliPath")) nmcliPath = obj.value("nmcliPath").toString();
    QMessageBox::information(this, tr("Ustawienia"), tr("Ustawienia zaimportowane."));
    // persist imported settings
    saveSettings();
}

void MainWindow::onShowDeviceInventory()
{
    QDialog d(this);
    d.setWindowTitle(tr("Lista urządzeń"));
    QVBoxLayout *l = new QVBoxLayout(&d);
    QListWidget *lw = new QListWidget(&d);
    for (int r=0; r<tableWidget->rowCount(); ++r) {
        QString ssid = tableWidget->item(r,0) ? tableWidget->item(r,0)->text() : QString();
        QString bssid = tableWidget->item(r,1) ? tableWidget->item(r,1)->text() : QString();
        QString chan = tableWidget->item(r,2) ? tableWidget->item(r,2)->text() : QString();
        QString sig;
        QWidget *w = tableWidget->cellWidget(r,3);
        if (w) { QProgressBar *pb = qobject_cast<QProgressBar*>(w); if (pb) sig = QString::number(pb->value()); }
        QString sec = tableWidget->item(r,4) ? tableWidget->item(r,4)->text() : QString();
        QString vendor = tr("Unknown");
        // simple vendor guess by OUI
        QString pref = bssid.section(':',0,2).toUpper();
        if (!pref.isEmpty()) vendor = pref;
        lw->addItem(QString("%1 — %2 — ch:%3 sig:%4 [%5]").arg(ssid, bssid, chan, sig, vendor));
    }
    l->addWidget(lw);
    d.exec();
}

void MainWindow::onShowHistory()
{
    QFile f(historyFilePath);
    if (!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this, tr("Historia"), tr("Brak historii.")); return; }
    QByteArray data = f.readAll();
    f.close();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    QJsonArray arr = doc.isArray() ? doc.array() : QJsonArray();
    QDialog d(this);
    d.setWindowTitle(tr("Historia skanów"));
    QVBoxLayout *l = new QVBoxLayout(&d);
    QListWidget *lw = new QListWidget(&d);
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) continue;
        QJsonObject o = v.toObject();
        QString ts = o.value("timestamp").toString();
        lw->addItem(ts);
    }
    l->addWidget(lw);
    QPushButton *loadBtn = new QPushButton(tr("Wczytaj"));
    l->addWidget(loadBtn);
    connect(loadBtn, &QPushButton::clicked, [&]{
        int idx = lw->currentRow(); if (idx < 0) return;
        QJsonObject rec = arr.at(idx).toObject();
        QJsonArray items = rec.value("items").toArray();
        tableWidget->setRowCount(0);
        for (const QJsonValue &it : items) {
            QJsonObject o = it.toObject();
            int row = tableWidget->rowCount(); tableWidget->insertRow(row);
            tableWidget->setItem(row,0,new QTableWidgetItem(o.value("ssid").toString()));
            QString bssid = o.value("bssid").toString(); if (anonymizeMAC && !bssid.isEmpty()) bssid = maskMac(bssid);
            tableWidget->setItem(row,1,new QTableWidgetItem(bssid));
            tableWidget->setItem(row,2,new QTableWidgetItem(o.value("chan").toString()));
            QProgressBar *pb = new QProgressBar; pb->setRange(0,100); pb->setValue(o.value("signal").toInt()); tableWidget->setCellWidget(row,3,pb);
            tableWidget->setItem(row,4,new QTableWidgetItem(o.value("security").toString()));
        }
        d.accept();
    });
    d.exec();
}

void MainWindow::onShowConsentDialog()
{
    QDialog d(this);
    d.setWindowTitle(tr("Formularz zgody"));
    QVBoxLayout *l = new QVBoxLayout(&d);
    QTextEdit *te = new QTextEdit(&d);
    te->setPlainText(tr("Tutaj wpisz treść zgody / zakres testów.\nUpewnij się, że masz pisemną zgodę właściciela sieci."));
    QCheckBox *agree = new QCheckBox(tr("Potwierdzam, że mam autoryzację właściciela sieci"), &d);
    QPushButton *ok = new QPushButton(tr("Zapisz"), &d);
    ok->setEnabled(false);
    connect(agree, &QCheckBox::toggled, ok, &QPushButton::setEnabled);
    l->addWidget(te); l->addWidget(agree); l->addWidget(ok);
    connect(ok, &QPushButton::clicked, [&]{
        QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dir);
        QString fn = dir + "/consent_" + QString::number(QDateTime::currentSecsSinceEpoch()) + ".txt";
        QFile f(fn); if (f.open(QIODevice::WriteOnly|QIODevice::Text)) { f.write((te->toPlainText() + "\n\nConfirmed: " + QDateTime::currentDateTime().toString()).toUtf8()); f.close(); }
        QMessageBox::information(this, tr("Zapisano"), tr("Zgoda zapisana."));
        d.accept();
    });
    d.exec();
}

void MainWindow::loadSettings()
{
    QSettings s;
    nmcliPath = s.value("nmcliPath", nmcliPath).toString();
    passiveMode = s.value("passiveMode", passiveMode).toBool();
    anonymizeMAC = s.value("anonymizeMAC", anonymizeMAC).toBool();
    int iv = s.value("interval", intervalSpin->value()).toInt(); intervalSpin->setValue(iv);
    bool autoOn = s.value("autoRefresh", autoRefreshCheck->isChecked()).toBool(); autoRefreshCheck->setChecked(autoOn);
}

void MainWindow::saveSettings()
{
    QSettings s;
    s.setValue("nmcliPath", nmcliPath);
    s.setValue("passiveMode", passiveMode);
    s.setValue("anonymizeMAC", anonymizeMAC);
    s.setValue("interval", intervalSpin->value());
    s.setValue("autoRefresh", autoRefreshCheck->isChecked());
}

QString MainWindow::maskMac(const QString &mac) const
{
    // mask last 3 octets: AA:BB:CC:DD:EE:FF -> AA:BB:CC:xx:xx:xx
    QStringList parts = mac.split(':');
    if (parts.size() < 6) return mac;
    for (int i=3;i<6;++i) parts[i] = "xx";
    return parts.join(':');
}

void MainWindow::onShowSettingsDialog()
{
    QDialog d(this);
    d.setWindowTitle(tr("Ustawienia"));
    QFormLayout *f = new QFormLayout(&d);
    QLineEdit *nmcliEdit = new QLineEdit(nmcliPath, &d);
    QCheckBox *anon = new QCheckBox(tr("Anonimizuj MAC w raportach"), &d);
    anon->setChecked(anonymizeMAC);
    QSpinBox *autoInt = new QSpinBox(&d); autoInt->setRange(1,3600); autoInt->setValue(intervalSpin->value());
    QPushButton *ok = new QPushButton(tr("Zapisz"), &d);
    f->addRow(tr("Ścieżka do nmcli"), nmcliEdit);
    f->addRow(tr("Anonimizacja"), anon);
    f->addRow(tr("Auto interval (s)"), autoInt);
    f->addRow(ok);
    connect(ok, &QPushButton::clicked, [&]{ nmcliPath = nmcliEdit->text(); intervalSpin->setValue(autoInt->value()); anonymizeMAC = anon->isChecked(); saveSettings(); d.accept(); });
    d.exec();
}

void MainWindow::onGenerateReport()
{
    // simple wrapper to save HTML or PDF
    onExportPdf();
}

void MainWindow::onSaveProfile()
{
    QString path = QFileDialog::getSaveFileName(this, tr("Zapisz profil"), QString(), "JSON (*.json)");
    if (path.isEmpty()) return;
    QJsonObject obj;
    obj["nmcliPath"] = nmcliPath;
    obj["passiveMode"] = passiveMode;
    obj["anonymizeMAC"] = anonymizeMAC;
    obj["interval"] = intervalSpin->value();
    obj["autoRefresh"] = autoRefreshCheck->isChecked();
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) { QMessageBox::warning(this, tr("Błąd"), tr("Nie można zapisać profilu.")); return; }
    f.write(QJsonDocument(obj).toJson()); f.close();
    QMessageBox::information(this, tr("Zapisano"), tr("Profil zapisany."));
}

void MainWindow::onLoadProfile()
{
    QString path = QFileDialog::getOpenFileName(this, tr("Wczytaj profil"), QString(), "JSON (*.json)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this, tr("Błąd"), tr("Nie można otworzyć pliku.")); return; }
    QByteArray d = f.readAll(); f.close();
    QJsonParseError perr; QJsonDocument doc = QJsonDocument::fromJson(d, &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) { QMessageBox::warning(this, tr("Błąd"), tr("Nieprawidłowy profil.")); return; }
    QJsonObject obj = doc.object();
    nmcliPath = obj.value("nmcliPath").toString(nmcliPath);
    passiveMode = obj.value("passiveMode").toBool(passiveMode);
    anonymizeMAC = obj.value("anonymizeMAC").toBool(anonymizeMAC);
    intervalSpin->setValue(obj.value("interval").toInt(intervalSpin->value()));
    autoRefreshCheck->setChecked(obj.value("autoRefresh").toBool(autoRefreshCheck->isChecked()));
    saveSettings();
    QMessageBox::information(this, tr("Wczytano"), tr("Profil wczytany."));
}

void MainWindow::ensureHistoryFile()
{
    QString dir = QFileInfo(historyFilePath).absolutePath();
    QDir().mkpath(dir);
    QFile f(historyFilePath);
    if (!f.exists()) {
        if (f.open(QIODevice::WriteOnly)) { QJsonDocument tmpDoc = QJsonDocument(QJsonArray()); f.write(tmpDoc.toJson()); f.close(); }
    }
}

void MainWindow::saveHistoryFromTable()
{
    QJsonArray arr;
    QFile f(historyFilePath);
    if (f.open(QIODevice::ReadOnly)) {
        QByteArray d = f.readAll(); f.close();
        QJsonDocument doc = QJsonDocument::fromJson(d);
        if (doc.isArray()) arr = doc.array();
    }
    QJsonObject rec;
    rec["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    QJsonArray items;
    for (int r=0; r<tableWidget->rowCount(); ++r) {
        QJsonObject it;
        it["ssid"] = tableWidget->item(r,0) ? tableWidget->item(r,0)->text() : QString();
        it["bssid"] = tableWidget->item(r,1) ? tableWidget->item(r,1)->text() : QString();
        it["chan"] = tableWidget->item(r,2) ? tableWidget->item(r,2)->text() : QString();
        int sig = 0; QWidget *w = tableWidget->cellWidget(r,3); if (w) { QProgressBar *pb = qobject_cast<QProgressBar*>(w); if (pb) sig = pb->value(); }
        it["signal"] = sig;
        it["security"] = tableWidget->item(r,4) ? tableWidget->item(r,4)->text() : QString();
        items.append(it);
    }
    rec["items"] = items;
    arr.append(rec);
    QFile fo(historyFilePath);
    if (fo.open(QIODevice::WriteOnly)) {
        QJsonDocument doc(arr);
        fo.write(doc.toJson());
        fo.close();
    }
}


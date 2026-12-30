#include "gui/mainwindow.h"
#include <algorithm>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>

#include "core/analyzer.h"
#include "core/cpu_scheduler.h"
#include "core/csv_io.h"
#include "core/disk_scheduler.h"
#include "core/memory_manager.h"
#include "gui/diskchartwidget.h"
#include "gui/ganttwidget.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }
QString num(double v, int prec = 2) { return QString::number(v, 'f', prec); }

QTableWidgetItem* cell(const QString& text, bool editable = false) {
    auto* it = new QTableWidgetItem(text);
    it->setTextAlignment(Qt::AlignCenter);
    if (!editable) it->setFlags(it->flags() & ~Qt::ItemIsEditable);
    return it;
}

void setupTable(QTableWidget* t, const QStringList& headers) {
    t->setColumnCount(headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->verticalHeader()->setVisible(false);
    t->setAlternatingRowColors(true);
}

QLabel* summaryLabel() {
    auto* l = new QLabel;
    l->setWordWrap(true);
    l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QFont f = l->font();
    f.setBold(true);
    l->setFont(f);
    return l;
}

const QColor kGood(200, 240, 200);
const QColor kBad(250, 205, 205);

}  // namespace

// ============================== construction ==============================

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(tr("System Resource Optimizer - CPU, Memory and Disk I/O Simulator"));
    resize(1200, 820);

    auto* tabs = new QTabWidget;
    tabs->addTab(buildWorkloadTab(), tr("1. Workload && Input"));
    tabs->addTab(buildCpuTab(), tr("2. CPU Scheduling"));
    tabs->addTab(buildMemoryTab(), tr("3. Memory Management"));
    tabs->addTab(buildDiskTab(), tr("4. Disk I/O"));
    tabs->addTab(buildAnalysisTab(), tr("5. Performance Analysis"));
    tabs->addTab(buildHistoryTab(), tr("6. History"));
    setCentralWidget(tabs);

    statusBar()->showMessage(tr("Pick a workload scenario, then run the simulations."));
    onGenerateWorkload();
    onRefreshHistory();
}

QWidget* MainWindow::buildWorkloadTab() {
    auto* page = new QWidget;
    auto* root = new QHBoxLayout(page);
    auto* left = new QVBoxLayout;
    auto* right = new QVBoxLayout;
    root->addLayout(left, 3);
    root->addLayout(right, 2);

    // --- scenario ---
    auto* gbScen = new QGroupBox(tr("Workload scenario"));
    auto* sl = new QGridLayout(gbScen);
    workloadCombo_ = new QComboBox;
    for (int t = 0; t < 4; ++t) workloadCombo_->addItem(q(sro::workloadName(static_cast<sro::WorkloadType>(t))));
    seedSpin_ = new QSpinBox;
    seedSpin_->setRange(0, 999999);
    seedSpin_->setValue(42);
    auto* genBtn = new QPushButton(tr("Generate workload"));
    descLabel_ = new QLabel;
    descLabel_->setWordWrap(true);
    sl->addWidget(new QLabel(tr("Scenario:")), 0, 0);
    sl->addWidget(workloadCombo_, 0, 1);
    sl->addWidget(new QLabel(tr("Random seed:")), 0, 2);
    sl->addWidget(seedSpin_, 0, 3);
    sl->addWidget(genBtn, 0, 4);
    sl->addWidget(descLabel_, 1, 0, 1, 5);
    left->addWidget(gbScen);
    connect(genBtn, &QPushButton::clicked, this, &MainWindow::onGenerateWorkload);
    connect(workloadCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { onGenerateWorkload(); });

    // --- processes ---
    auto* gbProc = new QGroupBox(tr("CPU workload: processes (editable)"));
    auto* pl = new QVBoxLayout(gbProc);
    processTable_ = new QTableWidget;
    setupTable(processTable_, {tr("PID"), tr("Arrival"), tr("Burst"), tr("Priority (low = urgent)")});
    pl->addWidget(processTable_);
    auto* pb = new QHBoxLayout;
    auto* addBtn = new QPushButton(tr("Add process"));
    auto* delBtn = new QPushButton(tr("Remove selected"));
    auto* loadBtn = new QPushButton(tr("Load CSV..."));
    auto* saveBtn = new QPushButton(tr("Save CSV..."));
    pb->addWidget(addBtn);
    pb->addWidget(delBtn);
    pb->addStretch();
    pb->addWidget(loadBtn);
    pb->addWidget(saveBtn);
    pl->addLayout(pb);
    auto* qrow = new QHBoxLayout;
    quantumSpin_ = new QSpinBox;
    quantumSpin_->setRange(1, 100);
    quantumSpin_->setValue(2);
    qrow->addWidget(new QLabel(tr("Round Robin time quantum:")));
    qrow->addWidget(quantumSpin_);
    qrow->addStretch();
    pl->addLayout(qrow);
    left->addWidget(gbProc, 1);
    connect(addBtn, &QPushButton::clicked, this, &MainWindow::onAddProcess);
    connect(delBtn, &QPushButton::clicked, this, &MainWindow::onRemoveProcess);
    connect(loadBtn, &QPushButton::clicked, this, &MainWindow::onLoadProcessesCsv);
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::onSaveProcessesCsv);

    // --- memory ---
    auto* gbMem = new QGroupBox(tr("Memory workload"));
    auto* ml = new QGridLayout(gbMem);
    blocksEdit_ = new QLineEdit;
    procSizesEdit_ = new QLineEdit;
    pageRefsEdit_ = new QLineEdit;
    framesSpin_ = new QSpinBox;
    framesSpin_->setRange(1, 64);
    framesSpin_->setValue(4);
    auto* refsBtn = new QPushButton(tr("Load from file..."));
    ml->addWidget(new QLabel(tr("Memory block sizes (KB):")), 0, 0);
    ml->addWidget(blocksEdit_, 0, 1, 1, 2);
    ml->addWidget(new QLabel(tr("Process sizes (KB):")), 1, 0);
    ml->addWidget(procSizesEdit_, 1, 1, 1, 2);
    ml->addWidget(new QLabel(tr("Page reference string:")), 2, 0);
    ml->addWidget(pageRefsEdit_, 2, 1);
    ml->addWidget(refsBtn, 2, 2);
    ml->addWidget(new QLabel(tr("Number of frames:")), 3, 0);
    ml->addWidget(framesSpin_, 3, 1);
    right->addWidget(gbMem);
    connect(refsBtn, &QPushButton::clicked, this, &MainWindow::onLoadPageRefs);

    // --- disk ---
    auto* gbDisk = new QGroupBox(tr("Disk workload"));
    auto* dl = new QGridLayout(gbDisk);
    diskReqEdit_ = new QLineEdit;
    auto* reqBtn = new QPushButton(tr("Load from file..."));
    headSpin_ = new QSpinBox;
    headSpin_->setRange(0, 1000000);
    diskSizeSpin_ = new QSpinBox;
    diskSizeSpin_->setRange(2, 1000000);
    diskSizeSpin_->setValue(200);
    dirCombo_ = new QComboBox;
    dirCombo_->addItems({tr("Towards higher cylinders"), tr("Towards lower cylinders")});
    dl->addWidget(new QLabel(tr("Request queue (cylinders):")), 0, 0);
    dl->addWidget(diskReqEdit_, 0, 1);
    dl->addWidget(reqBtn, 0, 2);
    dl->addWidget(new QLabel(tr("Initial head position:")), 1, 0);
    dl->addWidget(headSpin_, 1, 1);
    dl->addWidget(new QLabel(tr("Total cylinders:")), 2, 0);
    dl->addWidget(diskSizeSpin_, 2, 1);
    dl->addWidget(new QLabel(tr("Initial head direction:")), 3, 0);
    dl->addWidget(dirCombo_, 3, 1);
    right->addWidget(gbDisk);
    right->addStretch();
    connect(reqBtn, &QPushButton::clicked, this, &MainWindow::onLoadDiskRequests);
    return page;
}

QWidget* MainWindow::buildCpuTab() {
    auto* page = new QWidget;
    auto* v = new QVBoxLayout(page);
    auto* row = new QHBoxLayout;
    cpuAlgoCombo_ = new QComboBox;
    cpuAlgoCombo_->addItems({tr("FCFS"), tr("SJF (non-preemptive)"), tr("SRTF (preemptive SJF)"),
                             tr("Priority (non-preemptive)"), tr("Priority (preemptive)"), tr("Round Robin")});
    auto* run = new QPushButton(tr("Run simulation"));
    row->addWidget(new QLabel(tr("Algorithm:")));
    row->addWidget(cpuAlgoCombo_);
    row->addWidget(run);
    row->addStretch();
    v->addLayout(row);

    gantt_ = new GanttWidget;
    auto* scroll = new QScrollArea;
    scroll->setWidget(gantt_);
    scroll->setWidgetResizable(true);
    scroll->setMinimumHeight(170);
    scroll->setMaximumHeight(200);
    v->addWidget(scroll);

    cpuTable_ = new QTableWidget;
    setupTable(cpuTable_, {tr("PID"), tr("Arrival"), tr("Burst"), tr("Priority"), tr("Completion"),
                           tr("Waiting"), tr("Turnaround"), tr("Response")});
    v->addWidget(cpuTable_, 1);
    cpuSummary_ = summaryLabel();
    v->addWidget(cpuSummary_);
    connect(run, &QPushButton::clicked, this, &MainWindow::onRunCpu);
    return page;
}

QWidget* MainWindow::buildMemoryTab() {
    auto* page = new QWidget;
    auto* root = new QHBoxLayout(page);

    // allocation
    auto* gbA = new QGroupBox(tr("Memory allocation (fixed partitions)"));
    auto* av = new QVBoxLayout(gbA);
    auto* ar = new QHBoxLayout;
    allocCombo_ = new QComboBox;
    allocCombo_->addItems({tr("First Fit"), tr("Best Fit"), tr("Worst Fit")});
    auto* arun = new QPushButton(tr("Run allocation"));
    ar->addWidget(new QLabel(tr("Strategy:")));
    ar->addWidget(allocCombo_);
    ar->addWidget(arun);
    ar->addStretch();
    av->addLayout(ar);
    allocTable_ = new QTableWidget;
    setupTable(allocTable_, {tr("Process"), tr("Size"), tr("Placed in block"), tr("Block size"), tr("Internal frag")});
    av->addWidget(new QLabel(tr("Process placement")));
    av->addWidget(allocTable_, 1);
    blockTable_ = new QTableWidget;
    setupTable(blockTable_, {tr("Block"), tr("Size"), tr("Holds"), tr("Free in block")});
    av->addWidget(new QLabel(tr("Memory blocks")));
    av->addWidget(blockTable_, 1);
    allocSummary_ = summaryLabel();
    av->addWidget(allocSummary_);
    root->addWidget(gbA, 2);
    connect(arun, &QPushButton::clicked, this, &MainWindow::onRunAlloc);

    // paging
    auto* gbP = new QGroupBox(tr("Paging and page replacement"));
    auto* pv = new QVBoxLayout(gbP);
    auto* pr = new QHBoxLayout;
    pageCombo_ = new QComboBox;
    pageCombo_->addItems({tr("FIFO"), tr("LRU"), tr("Optimal")});
    auto* prun = new QPushButton(tr("Run paging"));
    pr->addWidget(new QLabel(tr("Algorithm:")));
    pr->addWidget(pageCombo_);
    pr->addWidget(prun);
    pr->addStretch();
    pv->addLayout(pr);
    pageTable_ = new QTableWidget;
    pageTable_->setAlternatingRowColors(false);
    pv->addWidget(pageTable_, 1);
    pageSummary_ = summaryLabel();
    pv->addWidget(pageSummary_);
    root->addWidget(gbP, 3);
    connect(prun, &QPushButton::clicked, this, &MainWindow::onRunPaging);
    return page;
}

QWidget* MainWindow::buildDiskTab() {
    auto* page = new QWidget;
    auto* v = new QVBoxLayout(page);
    auto* row = new QHBoxLayout;
    diskAlgoCombo_ = new QComboBox;
    diskAlgoCombo_->addItems({tr("FCFS"), tr("SSTF"), tr("SCAN"), tr("C-SCAN"), tr("LOOK")});
    auto* run = new QPushButton(tr("Run simulation"));
    row->addWidget(new QLabel(tr("Algorithm:")));
    row->addWidget(diskAlgoCombo_);
    row->addWidget(run);
    row->addStretch();
    v->addLayout(row);

    diskChart_ = new DiskChartWidget;
    auto* scroll = new QScrollArea;
    scroll->setWidget(diskChart_);
    scroll->setWidgetResizable(true);
    v->addWidget(scroll, 1);
    diskSummary_ = summaryLabel();
    v->addWidget(diskSummary_);
    diskPathLabel_ = new QLabel;
    diskPathLabel_->setWordWrap(true);
    diskPathLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(diskPathLabel_);
    connect(run, &QPushButton::clicked, this, &MainWindow::onRunDisk);
    return page;
}

QWidget* MainWindow::buildAnalysisTab() {
    auto* page = new QWidget;
    auto* v = new QVBoxLayout(page);
    auto* row = new QHBoxLayout;
    auto* run = new QPushButton(tr("Run all algorithms and recommend a strategy"));
    row->addWidget(run);
    row->addStretch();
    v->addLayout(row);

    analysisSummary_ = new QPlainTextEdit;
    analysisSummary_->setReadOnly(true);
    analysisSummary_->setMaximumHeight(170);
    QFont mono("Monospace");
    mono.setStyleHint(QFont::TypeWriter);
    analysisSummary_->setFont(mono);
    v->addWidget(analysisSummary_);

    auto* inner = new QWidget;
    auto* iv = new QVBoxLayout(inner);
    for (int i = 0; i < 4; ++i) {
        anaTitle_[i] = new QLabel;
        QFont f = anaTitle_[i]->font();
        f.setBold(true);
        f.setPointSize(f.pointSize() + 1);
        anaTitle_[i]->setFont(f);
        anaTable_[i] = new QTableWidget;
        anaTable_[i]->verticalHeader()->setVisible(false);
        anaTable_[i]->setEditTriggers(QAbstractItemView::NoEditTriggers);
        anaTable_[i]->setMinimumHeight(40 + 30 * (i == 0 ? 6 : i == 3 ? 5 : 3));
        anaNote_[i] = new QLabel;
        anaNote_[i]->setWordWrap(true);
        iv->addWidget(anaTitle_[i]);
        iv->addWidget(anaTable_[i]);
        iv->addWidget(anaNote_[i]);
    }
    iv->addStretch();
    auto* scroll = new QScrollArea;
    scroll->setWidget(inner);
    scroll->setWidgetResizable(true);
    v->addWidget(scroll, 1);
    connect(run, &QPushButton::clicked, this, &MainWindow::onRunAnalysis);
    return page;
}

QWidget* MainWindow::buildHistoryTab() {
    auto* page = new QWidget;
    auto* v = new QVBoxLayout(page);
    auto* row = new QHBoxLayout;
    auto* refresh = new QPushButton(tr("Refresh"));
    auto* clear = new QPushButton(tr("Clear history"));
    historyPathLabel_ = new QLabel;
    historyPathLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    row->addWidget(refresh);
    row->addWidget(clear);
    row->addWidget(historyPathLabel_, 1);
    v->addLayout(row);
    historyView_ = new QPlainTextEdit;
    historyView_->setReadOnly(true);
    historyView_->setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont mono("Monospace");
    mono.setStyleHint(QFont::TypeWriter);
    historyView_->setFont(mono);
    v->addWidget(historyView_, 1);
    connect(refresh, &QPushButton::clicked, this, &MainWindow::onRefreshHistory);
    connect(clear, &QPushButton::clicked, this, &MainWindow::onClearHistory);
    return page;
}

// ============================== helpers ==============================

sro::WorkloadType MainWindow::currentType() const {
    return static_cast<sro::WorkloadType>(workloadCombo_->currentIndex());
}

QString MainWindow::historyPath() const {
    return QDir::current().filePath("simulation_history.csv");
}

void MainWindow::fillProcessTable(const std::vector<sro::Process>& ps) {
    processTable_->setRowCount(0);
    processTable_->setRowCount(static_cast<int>(ps.size()));
    for (int r = 0; r < static_cast<int>(ps.size()); ++r) {
        processTable_->setItem(r, 0, cell(QString::number(ps[r].pid), true));
        processTable_->setItem(r, 1, cell(QString::number(ps[r].arrival), true));
        processTable_->setItem(r, 2, cell(QString::number(ps[r].burst), true));
        processTable_->setItem(r, 3, cell(QString::number(ps[r].priority), true));
    }
}

void MainWindow::applyWorkload(const sro::Workload& w) {
    descLabel_->setText(q(w.description));
    fillProcessTable(w.processes);
    quantumSpin_->setValue(w.quantum);
    blocksEdit_->setText(q(sro::joinInts(w.blockSizes)));
    procSizesEdit_->setText(q(sro::joinInts(w.procSizes)));
    pageRefsEdit_->setText(q(sro::joinInts(w.pageRefs)));
    framesSpin_->setValue(w.frames);
    diskReqEdit_->setText(q(sro::joinInts(w.diskRequests)));
    headSpin_->setValue(w.diskHead);
    diskSizeSpin_->setValue(w.diskSize);
    dirCombo_->setCurrentIndex(w.diskUp ? 0 : 1);
}

bool MainWindow::getProcesses(std::vector<sro::Process>& out) {
    std::vector<sro::Process> ps;
    for (int r = 0; r < processTable_->rowCount(); ++r) {
        int v[4];
        for (int c = 0; c < 4; ++c) {
            auto* it = processTable_->item(r, c);
            bool ok = false;
            v[c] = it ? it->text().trimmed().toInt(&ok) : 0;
            if (!ok) {
                QMessageBox::warning(this, tr("Invalid process table"),
                                     tr("Row %1, column %2 must be a whole number.").arg(r + 1).arg(c + 1));
                return false;
            }
        }
        if (v[1] < 0 || v[2] < 1) {
            QMessageBox::warning(this, tr("Invalid process table"),
                                 tr("Row %1: arrival must be >= 0 and burst must be >= 1.").arg(r + 1));
            return false;
        }
        sro::Process p;
        p.pid = v[0];
        p.arrival = v[1];
        p.burst = v[2];
        p.priority = v[3];
        ps.push_back(p);
    }
    std::vector<int> seenPids;
    for (const auto& p : ps) {
        if (std::find(seenPids.begin(), seenPids.end(), p.pid) != seenPids.end()) {
            QMessageBox::warning(this, tr("Duplicate PID"),
                                 tr("PID %1 is used more than once. Each process needs a unique PID.").arg(p.pid));
            return false;
        }
        seenPids.push_back(p.pid);
    }
    if (ps.empty()) {
        QMessageBox::warning(this, tr("No processes"), tr("Add at least one process first."));
        return false;
    }
    out = std::move(ps);
    return true;
}

bool MainWindow::readListField(QLineEdit* edit, const QString& label, std::vector<int>& out, bool positive) {
    std::vector<int> v;
    if (!sro::parseIntList(edit->text().toStdString(), v) || v.empty()) {
        QMessageBox::warning(this, tr("Invalid input"),
                             tr("\"%1\" must be a non-empty list of whole numbers separated by commas or spaces.").arg(label));
        return false;
    }
    for (int x : v) {
        if ((positive && x < 1) || (!positive && x < 0)) {
            QMessageBox::warning(this, tr("Invalid input"),
                                 tr("\"%1\" contains a value that is out of range (%2).").arg(label).arg(x));
            return false;
        }
    }
    out = std::move(v);
    return true;
}

bool MainWindow::getAllocInput(std::vector<int>& blocks, std::vector<int>& procs) {
    return readListField(blocksEdit_, tr("Memory block sizes"), blocks, true) &&
           readListField(procSizesEdit_, tr("Process sizes"), procs, true);
}

bool MainWindow::getPagingInput(std::vector<int>& refs, int& frames) {
    frames = framesSpin_->value();
    return readListField(pageRefsEdit_, tr("Page reference string"), refs, false);
}

bool MainWindow::getDiskInput(std::vector<int>& reqs, int& head, int& size, bool& up) {
    if (!readListField(diskReqEdit_, tr("Request queue"), reqs, false)) return false;
    head = headSpin_->value();
    size = diskSizeSpin_->value();
    up = dirCombo_->currentIndex() == 0;
    for (int c : reqs) {
        if (c >= size) {
            QMessageBox::warning(this, tr("Invalid input"),
                                 tr("Request %1 is outside the disk (0 - %2).").arg(c).arg(size - 1));
            return false;
        }
    }
    if (head >= size) {
        QMessageBox::warning(this, tr("Invalid input"),
                             tr("Head position must be between 0 and %1.").arg(size - 1));
        return false;
    }
    return true;
}

void MainWindow::logHistory(const QString& module, const QString& algorithm, const QString& results) {
    const std::vector<std::string> row = {
        QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(),
        workloadCombo_->currentText().toStdString(), module.toStdString(),
        algorithm.toStdString(), results.toStdString()};
    if (!sro::appendHistory(historyPath().toStdString(), row))
        statusBar()->showMessage(tr("Could not write %1").arg(historyPath()), 5000);
    onRefreshHistory();
}

// ============================== slots: workload ==============================

void MainWindow::onGenerateWorkload() {
    const sro::Workload w = sro::generateWorkload(currentType(), static_cast<unsigned>(seedSpin_->value()));
    applyWorkload(w);
    statusBar()->showMessage(tr("Generated %1 workload (seed %2).").arg(q(w.name)).arg(seedSpin_->value()), 4000);
}

void MainWindow::onAddProcess() {
    int next = 1;
    for (int r = 0; r < processTable_->rowCount(); ++r)
        if (auto* it = processTable_->item(r, 0)) next = std::max(next, it->text().toInt() + 1);
    const int row = processTable_->rowCount();
    processTable_->insertRow(row);
    processTable_->setItem(row, 0, cell(QString::number(next), true));
    processTable_->setItem(row, 1, cell("0", true));
    processTable_->setItem(row, 2, cell("5", true));
    processTable_->setItem(row, 3, cell("1", true));
}

void MainWindow::onRemoveProcess() {
    const int row = processTable_->currentRow();
    if (row >= 0) processTable_->removeRow(row);
}

void MainWindow::onLoadProcessesCsv() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Load processes"), QString(),
                                                      tr("CSV / text files (*.csv *.txt);;All files (*)"));
    if (path.isEmpty()) return;
    std::vector<sro::Process> ps;
    std::string err;
    if (!sro::loadProcessesCsv(path.toStdString(), ps, err)) {
        QMessageBox::warning(this, tr("Load failed"), q(err));
        return;
    }
    fillProcessTable(ps);
    statusBar()->showMessage(tr("Loaded %1 processes.").arg(ps.size()), 4000);
}

void MainWindow::onSaveProcessesCsv() {
    std::vector<sro::Process> ps;
    if (!getProcesses(ps)) return;
    const QString path = QFileDialog::getSaveFileName(this, tr("Save processes"), "processes.csv",
                                                      tr("CSV files (*.csv)"));
    if (path.isEmpty()) return;
    if (!sro::saveProcessesCsv(path.toStdString(), ps))
        QMessageBox::warning(this, tr("Save failed"), tr("Could not write %1").arg(path));
    else
        statusBar()->showMessage(tr("Saved %1").arg(path), 4000);
}

void MainWindow::onLoadPageRefs() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Load page reference string"), QString(),
                                                      tr("Text files (*.txt *.csv);;All files (*)"));
    if (path.isEmpty()) return;
    std::vector<int> v;
    std::string err;
    if (!sro::loadIntListFile(path.toStdString(), v, err)) {
        QMessageBox::warning(this, tr("Load failed"), q(err));
        return;
    }
    pageRefsEdit_->setText(q(sro::joinInts(v)));
}

void MainWindow::onLoadDiskRequests() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Load disk requests"), QString(),
                                                      tr("Text files (*.txt *.csv);;All files (*)"));
    if (path.isEmpty()) return;
    std::vector<int> v;
    std::string err;
    if (!sro::loadIntListFile(path.toStdString(), v, err)) {
        QMessageBox::warning(this, tr("Load failed"), q(err));
        return;
    }
    diskReqEdit_->setText(q(sro::joinInts(v)));
}

// ============================== slots: simulations ==============================

void MainWindow::onRunCpu() {
    std::vector<sro::Process> ps;
    if (!getProcesses(ps)) return;

    sro::CpuAlgo algo = sro::CpuAlgo::FCFS;
    bool preemptivePriority = false;
    switch (cpuAlgoCombo_->currentIndex()) {
        case 0: algo = sro::CpuAlgo::FCFS; break;
        case 1: algo = sro::CpuAlgo::SJF; break;
        case 2: algo = sro::CpuAlgo::SRTF; break;
        case 3: algo = sro::CpuAlgo::Priority; break;
        case 4: algo = sro::CpuAlgo::Priority; preemptivePriority = true; break;
        default: algo = sro::CpuAlgo::RoundRobin; break;
    }
    const sro::CpuResult r = sro::runCpuScheduling(algo, ps, quantumSpin_->value(), preemptivePriority);
    gantt_->setSlices(r.gantt);

    cpuTable_->setRowCount(static_cast<int>(r.procs.size()));
    for (int i = 0; i < static_cast<int>(r.procs.size()); ++i) {
        const auto& p = r.procs[i];
        const int vals[8] = {p.pid, p.arrival, p.burst, p.priority, p.completion, p.waiting, p.turnaround, p.response};
        for (int c = 0; c < 8; ++c) cpuTable_->setItem(i, c, cell(QString::number(vals[c])));
    }
    const QString name = q(sro::cpuAlgoName(algo, preemptivePriority));
    const QString summary =
        tr("%1:  avg waiting %2  |  avg turnaround %3  |  avg response %4  |  CPU utilization %5%  |  throughput %6 proc/unit")
            .arg(name, num(r.avgWaiting), num(r.avgTurnaround), num(r.avgResponse), num(r.cpuUtilization),
                 num(r.throughput, 3));
    cpuSummary_->setText(summary);
    logHistory("CPU", name, summary.section(':', 1).trimmed());
}

void MainWindow::onRunAlloc() {
    std::vector<int> blocks, procs;
    if (!getAllocInput(blocks, procs)) return;
    static const sro::AllocStrategy strategies[] = {sro::AllocStrategy::FirstFit, sro::AllocStrategy::BestFit,
                                                    sro::AllocStrategy::WorstFit};
    const auto s = strategies[allocCombo_->currentIndex()];
    const sro::AllocResult r = sro::runAllocation(s, blocks, procs);

    allocTable_->setRowCount(static_cast<int>(procs.size()));
    for (int i = 0; i < static_cast<int>(procs.size()); ++i) {
        const int b = r.assignedBlock[i];
        allocTable_->setItem(i, 0, cell(QString("P%1").arg(i + 1)));
        allocTable_->setItem(i, 1, cell(QString::number(procs[i])));
        allocTable_->setItem(i, 2, cell(b >= 0 ? QString("B%1").arg(b + 1) : tr("Not allocated")));
        allocTable_->setItem(i, 3, cell(b >= 0 ? QString::number(blocks[b]) : "-"));
        allocTable_->setItem(i, 4, cell(b >= 0 ? QString::number(blocks[b] - procs[i]) : "-"));
        const QColor c = b >= 0 ? kGood : kBad;
        for (int col = 0; col < 5; ++col) allocTable_->item(i, col)->setBackground(c);
    }
    blockTable_->setRowCount(static_cast<int>(blocks.size()));
    for (int b = 0; b < static_cast<int>(blocks.size()); ++b) {
        const int pi = r.blockUsedBy[b];
        blockTable_->setItem(b, 0, cell(QString("B%1").arg(b + 1)));
        blockTable_->setItem(b, 1, cell(QString::number(blocks[b])));
        blockTable_->setItem(b, 2, cell(pi >= 0 ? QString("P%1 (%2)").arg(pi + 1).arg(procs[pi]) : tr("empty")));
        blockTable_->setItem(b, 3, cell(QString::number(pi >= 0 ? blocks[b] - procs[pi] : blocks[b])));
    }
    const QString name = q(sro::allocName(s));
    const QString summary =
        tr("%1:  utilization %2%  |  internal fragmentation %3  |  external fragmentation %4  |  not allocated %5")
            .arg(name, num(r.utilization)).arg(r.internalFrag).arg(r.externalFrag).arg(r.unallocatedCount);
    allocSummary_->setText(summary);
    logHistory("Memory allocation", name, summary.section(':', 1).trimmed());
}

void MainWindow::onRunPaging() {
    std::vector<int> refs;
    int frames = 0;
    if (!getPagingInput(refs, frames)) return;
    static const sro::PageAlgo algos[] = {sro::PageAlgo::FIFO, sro::PageAlgo::LRU, sro::PageAlgo::Optimal};
    const auto a = algos[pageCombo_->currentIndex()];
    const sro::PageResult r = sro::runPageReplacement(a, refs, frames);

    QStringList headers = {tr("Step"), tr("Page")};
    for (int f = 0; f < frames; ++f) headers << tr("Frame %1").arg(f + 1);
    headers << tr("Result");
    setupTable(pageTable_, headers);
    pageTable_->setAlternatingRowColors(false);
    pageTable_->setRowCount(static_cast<int>(r.steps.size()));
    for (int i = 0; i < static_cast<int>(r.steps.size()); ++i) {
        const auto& st = r.steps[i];
        pageTable_->setItem(i, 0, cell(QString::number(i + 1)));
        pageTable_->setItem(i, 1, cell(QString::number(st.page)));
        for (int f = 0; f < frames; ++f)
            pageTable_->setItem(i, 2 + f, cell(st.frames[f] < 0 ? "-" : QString::number(st.frames[f])));
        QString res = st.fault ? tr("Fault") : tr("Hit");
        if (st.fault && st.victim >= 0) res += tr(" (evict %1)").arg(st.victim);
        pageTable_->setItem(i, 2 + frames, cell(res));
        const QColor c = st.fault ? kBad : kGood;
        for (int col = 0; col < headers.size(); ++col) pageTable_->item(i, col)->setBackground(c);
    }
    const QString name = q(sro::pageAlgoName(a));
    const QString summary = tr("%1 with %2 frames:  %3 page faults  |  %4 hits  |  hit ratio %5%  |  fault ratio %6%")
                                .arg(name).arg(frames).arg(r.faults).arg(r.hits).arg(num(r.hitRatio), num(r.faultRatio));
    pageSummary_->setText(summary);
    logHistory("Paging", name, summary.section(':', 1).trimmed());
}

void MainWindow::onRunDisk() {
    std::vector<int> reqs;
    int head = 0, size = 0;
    bool up = true;
    if (!getDiskInput(reqs, head, size, up)) return;
    static const sro::DiskAlgo algos[] = {sro::DiskAlgo::FCFS, sro::DiskAlgo::SSTF, sro::DiskAlgo::SCAN,
                                          sro::DiskAlgo::CSCAN, sro::DiskAlgo::LOOK};
    const auto a = algos[diskAlgoCombo_->currentIndex()];
    const sro::DiskResult r = sro::runDiskScheduling(a, reqs, head, size, up);
    diskChart_->setData(r.path, size);

    const QString name = q(sro::diskAlgoName(a));
    const QString summary = tr("%1:  total head movement %2 cylinders  |  average seek %3 cylinders/request  |  %4 requests")
                                .arg(name).arg(r.totalMovement).arg(num(r.avgSeek)).arg(r.requests);
    diskSummary_->setText(summary);
    QStringList parts;
    for (int c : r.path) parts << QString::number(c);
    diskPathLabel_->setText(tr("Head path: ") + parts.join(" -> "));
    logHistory("Disk I/O", name, summary.section(':', 1).trimmed());
}

void MainWindow::onRunAnalysis() {
    sro::Workload w;
    w.type = currentType();
    w.name = workloadCombo_->currentText().toStdString();
    if (!getProcesses(w.processes) || !getAllocInput(w.blockSizes, w.procSizes) ||
        !getPagingInput(w.pageRefs, w.frames) ||
        !getDiskInput(w.diskRequests, w.diskHead, w.diskSize, w.diskUp))
        return;
    w.quantum = quantumSpin_->value();

    const sro::AnalysisReport rep = sro::analyzeWorkload(w);
    analysisSummary_->setPlainText(q(rep.summary));
    for (int i = 0; i < 4 && i < static_cast<int>(rep.tables.size()); ++i) {
        const auto& t = rep.tables[i];
        anaTitle_[i]->setText(q(t.title));
        QStringList headers;
        for (const auto& h : t.headers) headers << q(h);
        anaTable_[i]->clear();
        anaTable_[i]->setColumnCount(headers.size());
        anaTable_[i]->setHorizontalHeaderLabels(headers);
        anaTable_[i]->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        anaTable_[i]->setRowCount(static_cast<int>(t.rows.size()));
        for (int r = 0; r < static_cast<int>(t.rows.size()); ++r) {
            for (int c = 0; c < static_cast<int>(t.rows[r].size()); ++c) {
                auto* it = cell(q(t.rows[r][c]));
                if (r == t.best) {
                    it->setBackground(kGood);
                    it->setForeground(Qt::black);
                    QFont f = it->font();
                    f.setBold(true);
                    it->setFont(f);
                }
                anaTable_[i]->setItem(r, c, it);
            }
        }
        anaNote_[i]->setText(q(t.note));
    }
    logHistory("Analysis", "All algorithms",
               q("CPU=" + rep.cpuBest + "; Alloc=" + rep.allocBest + "; Paging=" + rep.pageBest + "; Disk=" + rep.diskBest));
}

// ============================== slots: history ==============================

void MainWindow::onRefreshHistory() {
    historyPathLabel_->setText(tr("File: %1").arg(historyPath()));
    QFile f(historyPath());
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&f);
        historyView_->setPlainText(in.readAll());
        historyView_->moveCursor(QTextCursor::End);
    } else {
        historyView_->setPlainText(tr("No simulations recorded yet."));
    }
}

void MainWindow::onClearHistory() {
    if (QMessageBox::question(this, tr("Clear history"), tr("Delete all saved simulation history?")) !=
        QMessageBox::Yes)
        return;
    QFile::remove(historyPath());
    onRefreshHistory();
}

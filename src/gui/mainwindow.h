#pragma once
#include <QMainWindow>
#include <vector>

#include "core/types.h"
#include "core/workloads.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QTableWidget;
class QWidget;
class GanttWidget;
class DiskChartWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onGenerateWorkload();
    void onAddProcess();
    void onRemoveProcess();
    void onLoadProcessesCsv();
    void onSaveProcessesCsv();
    void onLoadPageRefs();
    void onLoadDiskRequests();
    void onRunCpu();
    void onRunAlloc();
    void onRunPaging();
    void onRunDisk();
    void onRunAnalysis();
    void onRefreshHistory();
    void onClearHistory();

private:
    QWidget* buildWorkloadTab();
    QWidget* buildCpuTab();
    QWidget* buildMemoryTab();
    QWidget* buildDiskTab();
    QWidget* buildAnalysisTab();
    QWidget* buildHistoryTab();

    // Input readers: show a warning and return false when the data is invalid.
    bool getProcesses(std::vector<sro::Process>& out);
    bool getAllocInput(std::vector<int>& blocks, std::vector<int>& procs);
    bool getPagingInput(std::vector<int>& refs, int& frames);
    bool getDiskInput(std::vector<int>& reqs, int& head, int& size, bool& up);
    bool readListField(QLineEdit* edit, const QString& label, std::vector<int>& out, bool positive);

    void fillProcessTable(const std::vector<sro::Process>& ps);
    void applyWorkload(const sro::Workload& w);
    sro::WorkloadType currentType() const;
    void logHistory(const QString& module, const QString& algorithm, const QString& results);
    QString historyPath() const;

    // Workload tab
    QComboBox* workloadCombo_ = nullptr;
    QSpinBox* seedSpin_ = nullptr;
    QLabel* descLabel_ = nullptr;
    QTableWidget* processTable_ = nullptr;
    QSpinBox* quantumSpin_ = nullptr;
    QLineEdit* blocksEdit_ = nullptr;
    QLineEdit* procSizesEdit_ = nullptr;
    QLineEdit* pageRefsEdit_ = nullptr;
    QSpinBox* framesSpin_ = nullptr;
    QLineEdit* diskReqEdit_ = nullptr;
    QSpinBox* headSpin_ = nullptr;
    QSpinBox* diskSizeSpin_ = nullptr;
    QComboBox* dirCombo_ = nullptr;

    // CPU tab
    QComboBox* cpuAlgoCombo_ = nullptr;
    GanttWidget* gantt_ = nullptr;
    QTableWidget* cpuTable_ = nullptr;
    QLabel* cpuSummary_ = nullptr;

    // Memory tab
    QComboBox* allocCombo_ = nullptr;
    QTableWidget* allocTable_ = nullptr;
    QTableWidget* blockTable_ = nullptr;
    QLabel* allocSummary_ = nullptr;
    QComboBox* pageCombo_ = nullptr;
    QTableWidget* pageTable_ = nullptr;
    QLabel* pageSummary_ = nullptr;

    // Disk tab
    QComboBox* diskAlgoCombo_ = nullptr;
    DiskChartWidget* diskChart_ = nullptr;
    QLabel* diskSummary_ = nullptr;
    QLabel* diskPathLabel_ = nullptr;

    // Analysis tab
    QPlainTextEdit* analysisSummary_ = nullptr;
    QLabel* anaTitle_[4] = {nullptr, nullptr, nullptr, nullptr};
    QTableWidget* anaTable_[4] = {nullptr, nullptr, nullptr, nullptr};
    QLabel* anaNote_[4] = {nullptr, nullptr, nullptr, nullptr};

    // History tab
    QPlainTextEdit* historyView_ = nullptr;
    QLabel* historyPathLabel_ = nullptr;
};

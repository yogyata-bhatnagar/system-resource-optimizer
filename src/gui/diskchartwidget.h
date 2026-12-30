#pragma once
#include <QWidget>
#include <vector>

// Plots the disk-head path: x = cylinder, y = order of service.
class DiskChartWidget : public QWidget {
    Q_OBJECT
public:
    explicit DiskChartWidget(QWidget* parent = nullptr);
    void setData(const std::vector<int>& path, int diskSize);
    QSize sizeHint() const override { return QSize(700, 300); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<int> path_;
    int diskSize_ = 200;
};

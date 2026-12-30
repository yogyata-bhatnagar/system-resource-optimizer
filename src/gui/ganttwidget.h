#pragma once
#include <QWidget>
#include <vector>

#include "core/types.h"

// Draws a CPU-scheduling Gantt chart.
class GanttWidget : public QWidget {
    Q_OBJECT
public:
    explicit GanttWidget(QWidget* parent = nullptr);
    void setSlices(const std::vector<sro::GanttSlice>& slices);
    QSize sizeHint() const override { return QSize(700, 130); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<sro::GanttSlice> slices_;
};

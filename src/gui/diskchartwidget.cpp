#include "gui/diskchartwidget.h"

#include <QPainter>
#include <algorithm>

DiskChartWidget::DiskChartWidget(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(260);
}

void DiskChartWidget::setData(const std::vector<int>& path, int diskSize) {
    path_ = path;
    diskSize_ = std::max(2, diskSize);
    setMinimumHeight(std::max(260, static_cast<int>(path_.size()) * 26 + 90));
    update();
}

void DiskChartWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().base());
    const QColor textColor = palette().color(QPalette::Text);

    if (path_.empty()) {
        p.setPen(textColor);
        p.drawText(rect(), Qt::AlignCenter, tr("Run a simulation to see the disk-head path"));
        return;
    }

    const int left = 40, right = 40, top = 50, rowH = 26;
    const double plotW = std::max(100, width() - left - right);
    auto xOf = [&](int cyl) { return left + plotW * cyl / (diskSize_ - 1); };
    auto yOf = [&](size_t i) { return top + static_cast<double>(i) * rowH; };

    // Axis with ticks
    p.setPen(textColor);
    p.drawText(left, 16, tr("Cylinder number (0 - %1)").arg(diskSize_ - 1));
    p.drawLine(QPointF(left, top - 14), QPointF(left + plotW, top - 14));
    const int ticks = 10;
    for (int i = 0; i <= ticks; ++i) {
        int cyl = (diskSize_ - 1) * i / ticks;
        double x = xOf(cyl);
        p.drawLine(QPointF(x, top - 18), QPointF(x, top - 10));
        p.drawText(QRectF(x - 20, top - 36, 40, 16), Qt::AlignCenter, QString::number(cyl));
        p.setPen(QPen(QColor(128, 128, 128, 60), 1, Qt::DotLine));
        p.drawLine(QPointF(x, top - 10), QPointF(x, yOf(path_.size() - 1) + 10));
        p.setPen(textColor);
    }

    // Path
    p.setPen(QPen(QColor(30, 100, 200), 2));
    for (size_t i = 1; i < path_.size(); ++i)
        p.drawLine(QPointF(xOf(path_[i - 1]), yOf(i - 1)), QPointF(xOf(path_[i]), yOf(i)));

    for (size_t i = 0; i < path_.size(); ++i) {
        const QPointF pt(xOf(path_[i]), yOf(i));
        p.setPen(Qt::black);
        p.setBrush(i == 0 ? QColor(60, 180, 75) : QColor(230, 90, 60));
        p.drawEllipse(pt, 4.5, 4.5);
        p.setPen(textColor);
        p.drawText(QRectF(pt.x() + 7, pt.y() - 9, 60, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   i == 0 ? tr("start %1").arg(path_[i]) : QString::number(path_[i]));
    }
}

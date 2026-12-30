#include "gui/ganttwidget.h"

#include <QPainter>
#include <algorithm>

GanttWidget::GanttWidget(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(130);
}

void GanttWidget::setSlices(const std::vector<sro::GanttSlice>& slices) {
    slices_ = slices;
    if (!slices_.empty()) {
        int total = slices_.back().end - slices_.front().start;
        setMinimumWidth(std::clamp(total * 14 + 40, 600, 12000));
    }
    update();
}

void GanttWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().base());
    const QColor textColor = palette().color(QPalette::Text);

    if (slices_.empty()) {
        p.setPen(textColor);
        p.drawText(rect(), Qt::AlignCenter, tr("Run a simulation to see the Gantt chart"));
        return;
    }

    const int margin = 20, top = 30, h = 50;
    const int t0 = slices_.front().start;
    const int t1 = slices_.back().end;
    const double scale = double(width() - 2 * margin) / std::max(1, t1 - t0);

    p.setPen(textColor);
    p.drawText(margin, 18, tr("Gantt chart (time units)"));

    QFont small = font();
    small.setPointSize(std::max(7, font().pointSize() - 1));
    for (const auto& s : slices_) {
        const double x = margin + (s.start - t0) * scale;
        const double w = (s.end - s.start) * scale;
        const QRectF r(x, top, w, h);
        const QColor fill = s.pid < 0 ? QColor(205, 205, 205) : QColor::fromHsv((s.pid * 47) % 360, 110, 235);
        p.setBrush(fill);
        p.setPen(Qt::black);
        p.drawRect(r);
        if (w >= 18) {
            p.setFont(font());
            p.drawText(r, Qt::AlignCenter, s.pid < 0 ? QStringLiteral("idle") : QStringLiteral("P%1").arg(s.pid));
        }
        p.setFont(small);
        p.setPen(textColor);
        p.drawText(QRectF(x - 14, top + h + 4, 28, 16), Qt::AlignCenter, QString::number(s.start));
    }
    p.setFont(small);
    p.setPen(textColor);
    p.drawText(QRectF(margin + (t1 - t0) * scale - 14, top + h + 4, 28, 16), Qt::AlignCenter, QString::number(t1));
}

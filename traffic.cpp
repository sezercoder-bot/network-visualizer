#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTextStream>
#include <QToolTip>
#include <QVBoxLayout>
#include <algorithm>
#include <iostream>
#include <numeric>
#include <stdexcept>

struct Traffic {
  QMap<QString, QMap<int, qint64>> streams;
  int duration = 0;
  int step() const { return (duration + 59) / 60; }
  QList<qint64> buckets(const QString &protocol) const {
    const int span = step();
    QList<qint64> result((duration + span - 1) / span, 0);
    for (auto i = streams.cbegin(); i != streams.cend(); ++i) {
      if (!protocol.isEmpty() && i.key() != protocol)
        continue;
      for (auto j = i.value().cbegin(); j != i.value().cend(); ++j)
        result[j.key() / span] += j.value();
    }
    return result;
  }
};

Traffic parse(QTextStream &in) {
  Traffic data;
  if (in.readLine() != "second,protocol,bytes")
    throw std::runtime_error("Expected second,protocol,bytes");
  const QRegularExpression row(R"(^([0-9]+),([a-zA-Z0-9]{1,16}),([0-9]+)$)");
  int line = 1;
  while (!in.atEnd()) {
    ++line;
    const auto match = row.match(in.readLine());
    bool okTime = false, okSize = false;
    const auto t = match.captured(1).toInt(&okTime);
    const auto size = match.captured(3).toLongLong(&okSize);
    if (!okTime || !okSize || t >= 86400 || size > 4294967296LL)
      throw std::runtime_error("Invalid row " + std::to_string(line));
    data.streams[match.captured(2).toUpper()][t] += size;
    data.duration = std::max(data.duration, t + 1);
  }
  if (!data.duration)
    throw std::runtime_error("Empty capture");
  return data;
}

class Plot : public QWidget {
public:
  QList<qint64> bars;
  int step = 1, duration = 0;
  Plot() {
    setMinimumSize(430, 230);
    setMouseTracking(true);
  }
  QRectF area() const { return QRectF(rect()).adjusted(18, 40, -18, -42); }
  void mouseMoveEvent(QMouseEvent *event) override {
    if (bars.isEmpty() || !area().contains(event->position())) {
      QToolTip::hideText();
      return;
    }
    int i = int((event->position().x() - area().left()) * bars.size() /
                area().width());
    if (i >= bars.size())
      return;
    QToolTip::showText(event->globalPosition().toPoint(),
                       QString("%1–%2 s  ·  %3 bytes")
                           .arg(i * step)
                           .arg(std::min((i + 1) * step, duration))
                           .arg(bars[i]),
                       this);
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.fillRect(rect(), QColor("#151e28"));
    if (bars.isEmpty())
      return;
    p.setRenderHint(QPainter::Antialiasing);
    const auto peak = *std::max_element(bars.begin(), bars.end());
    const auto box = area();
    const double stride = box.width() / bars.size();
    for (int k = 0; k <= 4; k++) {
      double y = box.bottom() - box.height() * k / 4;
      p.setPen(QColor("#2b3948"));
      p.drawLine(QPointF(box.left(), y), QPointF(box.right(), y));
    }
    for (int i = 0; i < bars.size(); i++) {
      const double h = peak ? box.height() * bars[i] / peak : 0;
      const double x = box.left() + stride * i;
      p.setPen(Qt::NoPen);
      p.setBrush(bars[i] == peak ? QColor("#f2c36d") : QColor("#65cec1"));
      p.drawRoundedRect(
          QRectF(x + stride * .1, box.bottom() - h, stride * .8, h), 3, 3);
      p.setPen(QColor("#dce7ee"));
      if (i % std::max(1, int(70 / stride) + 1) == 0)
        p.drawText(QPointF(x, box.bottom() + 25),
                   QString::number(i * step) + "s");
      QString label = QString::number(bars[i]);
      if (stride > p.fontMetrics().horizontalAdvance(label) + 6)
        p.drawText(QRectF(x, box.bottom() - h - 24, stride, 22),
                   Qt::AlignCenter, label);
    }
  }
};

class Explorer : public QWidget {
  Traffic data;
  QComboBox filter;
  QLabel info;
  Plot plot;
  QString file;
  QString sourcePath;
  QByteArray csv() const {
    QString text;
    QTextStream out(&text);
    out << "start_s,end_s_exclusive,protocol,bytes\n";
    for (int i = 0; i < plot.bars.size(); i++) {
      out << i * plot.step << ','
          << std::min((i + 1) * plot.step, plot.duration) << ','
          << (filter.currentIndex() ? filter.currentText() : "*") << ','
          << plot.bars[i] << '\n';
    }
    out.flush();
    return text.toUtf8();
  }

public:
  Explorer() {
    setWindowTitle("Network Visualizer");
    resize(880, 480);
    setStyleSheet(
        "QWidget{background:#0d141c;color:#e5edf4;font:15px sans-serif} "
        "QPushButton,QComboBox{padding:9px;background:#223140;border-radius:"
        "7px} QPushButton:hover{background:#365169}");
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(18);
    auto controls = new QHBoxLayout;
    auto title = new QLabel("Traffic volume");
    title->setStyleSheet("font:bold 24px sans-serif");
    controls->addWidget(title);
    controls->addStretch();
    controls->addWidget(&filter);
    auto open = new QPushButton("Open CSV");
    controls->addWidget(open);
    auto save = new QPushButton("Save PNG");
    controls->addWidget(save);
    auto exportCsv = new QPushButton("Save CSV");
    controls->addWidget(exportCsv);
    connect(exportCsv, &QPushButton::clicked, this, [this] {
      if (!data.duration)
        return;
      const auto path = QFileDialog::getSaveFileName(
          this, "Export buckets", "buckets.csv", "CSV (*.csv)");
      if (path.isEmpty())
        return;
      if (QFileInfo(path) == QFileInfo(sourcePath)) {
        QMessageBox::warning(this, "CSV", "Choose a separate output file.");
        return;
      }
      QSaveFile out(path);
      const auto bytes = csv();
      if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() ||
          !out.commit())
        QMessageBox::warning(this, "CSV", "Cannot save export");
    });
    layout->addLayout(controls);
    info.setTextFormat(Qt::PlainText);
    layout->addWidget(&info);
    layout->addWidget(&plot, 1);
    connect(&filter, &QComboBox::currentIndexChanged, this,
            [this] { refresh(); });
    connect(open, &QPushButton::clicked, this, [this] {
      const auto path = QFileDialog::getOpenFileName(
          this, "Open traffic export", {}, "CSV (*.csv)");
      if (!path.isEmpty())
        load(path);
    });
    connect(save, &QPushButton::clicked, this, [this] {
      if (!data.duration)
        return;
      const auto path = QFileDialog::getSaveFileName(
          this, "Save chart", "traffic.png", "PNG (*.png)");
      if (!path.isEmpty() && QFileInfo(path) == QFileInfo(sourcePath)) {
        QMessageBox::warning(this, "PNG", "Choose another file");
        return;
      }
      if (!path.isEmpty() && !grab().save(path, "PNG"))
        QMessageBox::warning(this, "PNG", "Could not save chart");
    });
  }
  bool load(const QString &path, bool quiet = false) {
    try {
      QFile f(path);
      if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        throw std::runtime_error("Unable to read file");
      QTextStream in(&f);
      data = parse(in);
      sourcePath = QFileInfo(path).absoluteFilePath();
      file = QFileInfo(path).fileName();
      filter.blockSignals(true);
      filter.clear();
      filter.addItem("All protocols");
      filter.addItems(data.streams.keys());
      filter.blockSignals(false);
      refresh();
      return true;
    } catch (const std::exception &e) {
      if (!quiet)
        QMessageBox::warning(this, "CSV", e.what());
      return false;
    }
  }
  void refresh() {
    if (!data.duration)
      return;
    plot.step = data.step();
    plot.duration = data.duration;
    plot.bars = data.buckets(filter.currentIndex() > 0 ? filter.currentText()
                                                       : QString());
    const auto &bars = plot.bars;
    info.setText(
        QString("%1    ·    %2 bytes    ·    Peak %3 bytes    ·    %4 s / bar")
            .arg(file)
            .arg(std::accumulate(bars.begin(), bars.end(), qint64(0)))
            .arg(*std::max_element(bars.begin(), bars.end()))
            .arg(plot.step));
    plot.update();
  }
  bool testSample() {
    if (!load("traffic.csv", true))
      return false;
    filter.setCurrentText("ICMP");
    const auto result = csv();
    return result.count('\n') == 11 && result.contains("4,5,ICMP,64\n") &&
           result.contains("0,1,ICMP,0\n") &&
           info.text().contains("128 bytes") && plot.bars.size() == 10 &&
           plot.bars[4] == 64 && plot.bars[8] == 64 && !grab().isNull();
  }
};
int main(int argc, char **argv) {
  QApplication app(argc, argv);
  Explorer w;
  if (app.arguments().contains("--test")) {
    QString s = "second,protocol,bytes\n0,tcp,10\n1,TCP,3\n60,UDP,8\n";
    QTextStream input(&s);
    auto d = parse(input);
    if (d.step() != 2 || d.buckets("TCP")[0] != 13 ||
        d.buckets("UDP")[30] != 8 || !w.testSample())
      return 1;
    QString bad = "second,protocol,bytes\n86400,TCP,9\n";
    QTextStream invalid(&bad);
    try {
      parse(invalid);
      return 1;
    } catch (const std::runtime_error &) {
    }
    std::cout << "Native chart, filters, gaps and validation passed\n";
    return 0;
  }
  w.show();
  w.load(app.arguments().value(1, "traffic.csv"));
  return app.exec();
}

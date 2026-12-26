"""Show recorded traffic volumes using a local CSV export."""
import csv
from collections import Counter
from pathlib import Path
import sys

from PySide6.QtCore import Qt
from PySide6.QtGui import QColor, QPainter
from PySide6.QtWidgets import (QApplication, QComboBox, QFileDialog, QHBoxLayout,
                               QLabel, QMessageBox, QPushButton, QVBoxLayout, QWidget)


def load(path):
    totals = Counter()
    with path.open(encoding="utf-8-sig", newline="") as stream:
        rows = csv.reader(stream, strict=True)
        if next(rows, []) != ["second", "protocol", "bytes"]:
            raise ValueError("Expected second,protocol,bytes")
        for row in rows:
            try:
                raw_second, protocol, raw_size = row
                if not (raw_second.isascii() and raw_second.isdigit()
                        and raw_size.isascii() and raw_size.isdigit()):
                    raise ValueError
                second, size = int(raw_second), int(raw_size)
                if not (0 <= second < 86400 and 0 <= size <= 2**32):
                    raise ValueError
                if not (protocol.isascii() and protocol.isalnum() and len(protocol) <= 16):
                    raise ValueError
            except ValueError as error:
                raise ValueError(f"Invalid record on line {rows.line_num}") from error
            totals[second, protocol.upper()] += size
    if not totals:
        raise ValueError("Empty capture")
    return totals


class Chart(QWidget):
    def __init__(self):
        super().__init__()
        self.setMinimumSize(400, 220)
        self.values = []
        self.step = 1

    def paintEvent(self, event):
        if not self.values:
            return
        painter = QPainter(self)
        width = (self.width() - 36) / len(self.values)
        peak = max(max(self.values), 1)
        bottom = self.height() - 36
        for index, value in enumerate(self.values):
            x = int(18 + index * width)
            height = int(value / peak * (bottom - 30))
            painter.fillRect(x, bottom - height, max(1, int(width * 0.82)), height,
                             QColor("#edbe72" if value == peak else "#67c7bd"))
            if width > 50:
                painter.drawText(x, bottom - height - 8, str(value))
            if index % max(1, int(70 / width) + 1) == 0:
                painter.drawText(x, bottom + 22, f"{index * self.step}s")
        painter.end()


class Window(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("Traffic · Network Visualizer")
        self.resize(840, 440)
        self.setStyleSheet("""
            QWidget { background: #10151b; color: #edf1f3; font: 15px sans-serif; }
            QComboBox, QPushButton { padding: 9px; background: #26313e; border-radius: 7px; }
        """)
        layout = QVBoxLayout(self)
        layout.setContentsMargins(24, 20, 24, 20)
        controls = QHBoxLayout()
        layout.addLayout(controls)
        title = QLabel("Traffic volume")
        title.setStyleSheet("font: bold 26px sans-serif")
        controls.addWidget(title)
        controls.addStretch()
        self.filter = QComboBox()
        controls.addWidget(self.filter)
        button = QPushButton("Open CSV")
        controls.addWidget(button)
        self.info = QLabel()
        self.info.setTextFormat(Qt.PlainText)
        layout.addWidget(self.info)
        self.chart = Chart()
        layout.addWidget(self.chart)
        self.filter.currentIndexChanged.connect(self.refresh)
        button.clicked.connect(self.open_file)
        self.show_data(Path(__file__).with_name("traffic.csv"))

    def open_file(self):
        name, _ = QFileDialog.getOpenFileName(self, "Traffic export", "", "CSV (*.csv)")
        if name:
            try:
                self.show_data(Path(name))
            except (OSError, ValueError, csv.Error) as error:
                QMessageBox.warning(self, "CSV", str(error))

    def show_data(self, path):
        self.data = load(path)
        self.filename = path.name
        self.filter.blockSignals(True)
        self.filter.clear()
        self.filter.addItem("All protocols")
        self.filter.addItems(sorted({p for _, p in self.data}))
        self.filter.blockSignals(False)
        self.refresh()

    def refresh(self):
        duration = 1 + max(second for second, _ in self.data)
        step = (duration + 59) // 60
        values = [0] * ((duration + step - 1) // step)
        for (second, protocol), size in self.data.items():
            if self.filter.currentIndex() == 0 or protocol == self.filter.currentText():
                values[second // step] += size
        self.chart.values = values
        self.chart.step = step
        self.chart.update()
        self.info.setText(f"{self.filename}    ·    {sum(values):,} bytes    ·    Peak {max(values):,} bytes    ·    {step}s per bar")


if __name__ == "__main__":
    app = QApplication(sys.argv)
    window = Window()
    window.show()
    sys.exit(app.exec())

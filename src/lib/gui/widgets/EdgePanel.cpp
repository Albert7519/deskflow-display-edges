// Created for Deskflow Edges by Albert7519 on 2026-12-27.
// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "EdgePanel.h"
#include "DisplayArrangement.h"
#include "common/DisplayEdges.h"
#include "common/I18N.h"
#include "common/Settings.h"

#include <CoreGraphics/CoreGraphics.h>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>
#include <QStandardItemModel>
#include <QSlider>
#include <algorithm>

using namespace deskflow::server;

namespace {
QString label(const char *en, const char *zh)
{
  return QString::fromUtf8(I18N::currentLanguage().startsWith("zh") ? zh : en);
}

QRect box(const Display &d)
{
  return {d.x.begin, d.y.begin, d.x.end - d.x.begin, d.y.end - d.y.begin};
}

struct Snapshot
{
  QList<CGDirectDisplayID> ids;
  QList<QRect> boxes;
  QStringList names;
  bool matches(const Snapshot &now, const QList<QRect> &expected) const
  {
    return ids == now.ids && now.boxes == expected;
  }
};

Snapshot snapshot()
{
  uint32_t n = 0;
  if (CGGetActiveDisplayList(0, nullptr, &n) != kCGErrorSuccess || n == 0)
    return {};
  QList<CGDirectDisplayID> ids(n);
  if (CGGetActiveDisplayList(n, ids.data(), &n) != kCGErrorSuccess)
    return {};
  ids.resize(n);
  const auto main = CGMainDisplayID();
  if (!ids.removeOne(main))
    return {};
  std::sort(ids.begin(), ids.end());
  ids.prepend(main);
  Snapshot result;
  for (auto id : ids) {
    if (CGDisplayIsInMirrorSet(id))
      return {};
    const auto b = CGDisplayBounds(id);
    const QRect r(int(b.origin.x), int(b.origin.y), int(b.size.width), int(b.size.height));
    if (!r.isValid())
      return {};
    QString name = label("Mac display", "Mac 屏幕");
    for (auto *screen : QGuiApplication::screens())
      if (screen->geometry().topLeft() == r.topLeft())
        name = screen->name();
    result.ids << id;
    result.boxes << r;
    result.names << (CGDisplayIsBuiltin(id) ? label("Built-in display", "Mac 内屏") : name);
  }
  return result;
}

// Apply all local changes as one Core Graphics transaction. The main display
// stays the origin. An edit of remote rectangles never enters this function.
bool moveDisplays(const Snapshot &before, const QList<QRect> &positions, CGConfigureOption scope)
{
  if (positions.size() != before.ids.size() || positions.empty() || positions.first().topLeft() != QPoint())
    return false;
  CGDisplayConfigRef changes = nullptr;
  if (CGBeginDisplayConfiguration(&changes) != kCGErrorSuccess)
    return false;
  for (int i = 1; i < positions.size(); ++i) {
    const auto r = positions.at(i);
    if (CGConfigureDisplayOrigin(changes, before.ids.at(i), r.x(), r.y()) != kCGErrorSuccess) {
      CGCancelDisplayConfiguration(changes);
      return false;
    }
  }
  return CGCompleteDisplayConfiguration(changes, scope) == kCGErrorSuccess;
}

ScreenLayout initial(const Snapshot &host, const QStringList &peers, const QString &mode, bool editing)
{
  ScreenLayout layout;
  DisplayEdges geometry;
  for (const auto &r : host.boxes) {
    layout.tiles.append(Tile{{}, r});
    geometry.displays.push_back({{r.x(), r.right() + 1}, {r.y(), r.bottom() + 1}});
  }
  if (host.boxes.empty() || peers.empty())
    return layout;
  geometry.laptopOnly = host.ids.size() == 1 && CGDisplayIsBuiltin(host.ids.first());
  if (mode == "free") {
    if (auto saved = ScreenLayout::load(Settings::value(Settings::Server::ScreenMap).toString(), host.boxes, peers)) {
      // Core Graphics may enumerate displays in a different order after sleep.
      for (const auto &tile : saved->tiles)
        if (!tile.local())
          layout.tiles.append(tile);
      return layout;
    }
  }
  if (peers.size() == 1) {
    if (auto plan = geometry.plan(mode.toStdString())) {
      layout.tiles.append(Tile{peers.front(), box(plan->peer)});
      return layout;
    }
  }
  if (editing) {
    for (const auto &name : peers) {
      const auto rightmost = std::max_element(layout.tiles.cbegin(), layout.tiles.cend(),
          [](const auto &a, const auto &b) { return a.box.right() < b.box.right(); })->box;
      const auto height = std::max(300, rightmost.height());
      layout.tiles.append(Tile{name, {rightmost.right() + 1, rightmost.top(), height * 8 / 5, height}});
    }
  }
  return layout;
}

QStringList namesFor(const Snapshot &host, const ScreenLayout &layout)
{
  QStringList names = host.names;
  for (const auto &tile : layout.tiles)
    if (!tile.local())
      names << tile.peer;
  return names;
}

int routes(const ScreenLayout &layout)
{
  int count = 0;
  for (const auto &edge : layout.contacts())
    if (edge.from < edge.to && layout.tiles[edge.from].peer != layout.tiles[edge.to].peer)
      ++count;
  return count;
}

QString errorText(ScreenLayout::Issue issue)
{
  using enum ScreenLayout::Issue;
  switch (issue) {
  case Overlap: return label("Separate the overlapping screens", "请分开红色重叠区域");
  case LocalGap: return label("Join the Mac displays along an edge", "请让 Mac 各屏幕通过边缘相连");
  case Gap: return label("Join each screen along an edge", "请让每块屏幕至少有一段边缘相连");
  case Invalid: return label("Invalid screen dimensions", "请检查屏幕尺寸");
  case None: return {};
  }
  return {};
}
} // namespace

EdgePanel::EdgePanel(QWidget *parent, std::function<void()> restart) : QWidget(parent), m_restart(std::move(restart))
{
  auto layout = new QVBoxLayout(this);
  layout->setContentsMargins(4, 6, 4, 5);
  layout->setSpacing(7);
  auto toolbar = new QHBoxLayout();
  auto title = new QLabel(label("Layout", "布局"), this);
  auto f = font();
  f.setWeight(QFont::DemiBold);
  title->setFont(f);
  toolbar->addWidget(title);
  m_mode = new QComboBox(this);
  title->setBuddy(m_mode);
  m_mode->addItem(label("Standard grid", "标准网格"), QString());
  m_mode->addItem(label("Top right", "右上方"), "NE");
  m_mode->addItem(label("Top left", "左上方"), "NW");
  m_mode->addItem(label("Bottom right", "右下方"), "SE");
  m_mode->addItem(label("Bottom left", "左下方"), "SW");
  m_mode->addItem(label("Free layout", "自由排列"), "free");
  m_mode->setCurrentIndex(qMax(0, m_mode->findData(Settings::value(Settings::Server::DisplayCorner))));
  toolbar->addWidget(m_mode);
  toolbar->addStretch();
  m_adjust = new QPushButton(label("Arrange…", "调整布局…"), this);
  m_adjust->setObjectName("arrangeButton");
  m_adjust->setToolTip(label("Preview a new display arrangement before updating macOS.",
                             "拖动屏幕预览新的位置，点「完成」后才会修改 macOS 显示器排列。"));
  toolbar->addWidget(m_adjust);
  layout->addLayout(toolbar);
  m_map = new DisplayCanvas(this, false);
  m_map->setFixedHeight(202);
  m_map->edit = [this] { m_adjust->click(); };
  layout->addWidget(m_map);
  m_hint = new QLabel(this);
  m_hint->setTextFormat(Qt::PlainText);
  m_hint->setWordWrap(true);
  m_hint->setAlignment(Qt::AlignCenter);
  auto caption = font();
  caption.setPixelSize(12);
  m_hint->setFont(caption);
  layout->addWidget(m_hint);
  connect(m_adjust, &QPushButton::clicked, this, [this] { adjustLayout(); });
  connect(m_mode, &QComboBox::activated, this, [this](int) {
    if (Settings::value(Settings::Server::DisplayCorner).toString() == m_mode->currentData().toString())
      return;
    if (m_mode->currentData().toString() == "free") {
      m_mode->setCurrentIndex(qMax(0, m_mode->findData(Settings::value(Settings::Server::DisplayCorner))));
      adjustLayout(true);
      return;
    }
    if (peers().size() != 1 && !m_mode->currentData().toString().isEmpty()) {
      refresh();
      return;
    }
    Settings::setValue(Settings::Server::DisplayCorner, m_mode->currentData());
    refresh();
    m_restart();
  });
  auto debounce = new QTimer(this);
  debounce->setSingleShot(true);
  debounce->setInterval(250);
  connect(debounce, &QTimer::timeout, this, &EdgePanel::refresh);
  const auto watch = [debounce](QScreen *screen) {
    connect(screen, &QScreen::geometryChanged, debounce, [debounce] { debounce->start(); });
    debounce->start();
  };
  for (auto *screen : QGuiApplication::screens())
    watch(screen);
  connect(qApp, &QGuiApplication::screenAdded, this, watch);
  connect(qApp, &QGuiApplication::screenRemoved, this, [debounce] { debounce->start(); });
  refresh();
}


QStringList EdgePanel::peers() const
{
  auto names = Settings::knownComputers();
  names.removeAll(Settings::value(Settings::Core::ComputerName).toString());
  names.removeAll(QString());
  names.removeDuplicates();
  names.sort();
  return names;
}

void EdgePanel::setClients(const QStringList &clients)
{
  m_clients = clients;
  refresh();
}

void EdgePanel::refresh()
{
  const auto clients = peers();
  const auto mode = Settings::value(Settings::Server::DisplayCorner).toString();
  m_mode->setCurrentIndex(qMax(0, m_mode->findData(mode)));
  const auto host = snapshot();
  const auto scene = initial(host, clients, mode, false);
  m_mode->setEnabled(!clients.isEmpty());
  if (auto *model = qobject_cast<QStandardItemModel *>(m_mode->model()))
    for (int i = 1; i < m_mode->count() - 1; ++i)
      model->item(i)->setEnabled(clients.size() == 1);
  m_adjust->setEnabled(!clients.empty() && !host.boxes.empty());
  m_map->showLayout(scene, namesFor(host, scene), m_clients);
  if (clients.empty())
    m_hint->setText(label("Configure a client to start arranging screens.", "先在「配置服务器」中添加客户端。"));
  else if (host.boxes.empty())
    m_hint->setText(label("Use extended displays to arrange screens.", "请退出镜像显示后再排列屏幕。"));
  else if (!routes(scene))
    m_hint->setText(mode.isEmpty() ? label("Using the server grid. Arrange screens for custom crossings.", "当前使用标准网格。点「调整布局」可自由排列屏幕。")
                                  : label("Screens changed. Using the grid until you adjust the layout.", "屏幕或客户端已变化，暂用标准网格。点「调整布局」重新排列。"));
  else
    m_hint->setText(label("%1 displays   ·   %2 crossings   ·   Click the map to edit",
                          "%1 块屏幕   ·   %2 段跨机边缘   ·   点击布局图编辑").arg(scene.tiles.size()).arg(routes(scene)));
}

void EdgePanel::adjustLayout(bool useSaved)
{
  const auto host = snapshot();
  const auto clients = peers();
  if (host.boxes.empty() || clients.empty())
    return;
  const auto mode = Settings::value(Settings::Server::DisplayCorner).toString();
  const bool restore = useSaved && ScreenLayout::load(Settings::value(Settings::Server::ScreenMap).toString(),
                                                       host.boxes, clients).has_value();
  const auto scene = initial(host, clients, restore ? QStringLiteral("free") : mode, true);
  const auto names = namesFor(host, scene);
  QDialog dialog(window(), Qt::Sheet);
  dialog.setObjectName("arrangeDisplays");
  dialog.setWindowTitle(label("Screen layout", "屏幕布局"));
  dialog.setWindowModality(Qt::WindowModal);
  dialog.resize(796, 572);
  auto layout = new QVBoxLayout(&dialog);
  layout->setContentsMargins(20, 18, 20, 18);
  layout->setSpacing(0);
  auto title = new QLabel(dialog.windowTitle(), &dialog);
  auto heading = title->font();
  heading.setPixelSize(18);
  heading.setWeight(QFont::DemiBold);
  title->setFont(heading);
  auto header = new QHBoxLayout;
  header->setSpacing(6);
  header->addWidget(title);
  header->addStretch();
  auto button = [&](const QString &name) {
    auto *b = new QPushButton(name, &dialog);
    b->setAutoDefault(false);
    header->addWidget(b);
    return b;
  };
  auto *row = button(label("Row", "横排"));
  auto *column = button(label("Column", "竖排"));
  header->addSpacing(10);
  auto *undo = button(label("Undo", "撤销"));
  auto *redo = button(label("Redo", "重做"));
  auto *reset = button(label("Reset", "还原"));
  layout->addLayout(header);
  layout->addSpacing(9);
  auto info = new QLabel(label("Drag screens to move, arrows to split, or white handles to resize. Option turns off snapping.",
                               "拖动屏幕改变位置，拖动双向箭头调整分界，白色角点可缩放远端屏幕。按住 Option 暂停吸附。"), &dialog);
  auto secondary = dialog.palette().windowText().color();
  secondary.setAlpha(172);
  auto muted = info->palette();
  muted.setColor(QPalette::WindowText, secondary);
  info->setPalette(muted);
  info->setWordWrap(true);
  layout->addWidget(info);
  layout->addSpacing(14);
  auto canvas = new DisplayCanvas(&dialog, true);
  canvas->setObjectName("arrangementCanvas");
  layout->addWidget(canvas, 1);
  layout->addSpacing(16);
  auto actions = new QHBoxLayout;
  actions->setSpacing(10);
  auto zoom = new QSlider(Qt::Horizontal, &dialog);
  zoom->setAccessibleName(label("Canvas zoom", "画布缩放"));
  zoom->setRange(35, 100);
  zoom->setValue(100);
  zoom->setFixedWidth(86);
  auto zoomTitle = new QLabel(label("Zoom", "缩放"), &dialog);
  zoomTitle->setPalette(muted);
  actions->addWidget(zoomTitle);
  actions->addWidget(zoom);
  actions->addSpacing(8);
  connect(zoom, &QSlider::valueChanged, canvas, &DisplayCanvas::setZoom);
  auto note = new QLabel(&dialog);
  note->setObjectName("splitNote");
  note->setTextFormat(Qt::PlainText);
  note->setIndent(0);
  note->setAlignment(Qt::AlignCenter);
  auto small = note->font();
  small.setPixelSize(12);
  note->setFont(small);
  note->setPalette(muted);
  actions->addWidget(note, 1);
  note->setWordWrap(true);
  auto cancel = new QPushButton(label("Cancel", "取消"), &dialog);
  cancel->setAutoDefault(false);
  auto done = new QPushButton(label("Done", "完成"), &dialog);
  done->setObjectName("applyArrangement");
  done->setDefault(true);
  const bool dark = dialog.palette().window().color().lightness() < 128;
  const auto buttons = QStringLiteral(
      "QPushButton { border: none; border-radius: 8px; min-width: 68px; padding: 0 9px; "
      "height: 31px; font-size: 13px; font-weight: 500; background: %1; }"
      "QPushButton:hover { background: %2; } QPushButton:pressed { background: %3; }"
      "QPushButton:focus { border: 1px solid #769af7; }"
      "QPushButton:disabled { color: %4; background: transparent; }"
  ).arg(dark ? "#36373c" : "#e4e6ec", dark ? "#44464d" : "#dce1ec", dark ? "#303138" : "#ced4df",
        dark ? "#90939e" : "#737886");
  for (auto *b : {row, column, undo, redo, reset})
    b->setStyleSheet(QString(buttons).replace("68px", "36px").replace("31px", "27px"));
  cancel->setStyleSheet(buttons);
  done->setStyleSheet(buttons + QStringLiteral(
      "QPushButton { background: #3266de; color: white; font-weight: 600; }"
      "QPushButton:hover { background: #4677ea; } QPushButton:pressed { background: #2752c0; }"
  ));
  actions->addWidget(cancel);
  actions->addWidget(done);
  layout->addLayout(actions);
  canvas->changed = [&] {
    const auto &a = canvas->arrangement();
    const auto error = errorText(a.issue());
    const bool busy = canvas->dragging();
    undo->setEnabled(canvas->canUndo() && !busy);
    redo->setEnabled(canvas->canRedo() && !busy);
    reset->setEnabled(a != scene && !busy);
    done->setEnabled(error.isEmpty() && !busy);
    const auto i = canvas->selected();
    const auto tile = i >= 0 ? a.tiles.at(i) : Tile{};
    const QString detail = i >= 0
        ? label("%1  ·  %2 × %3", "%1  ·  %2 × %3").arg(note->fontMetrics().elidedText(names.value(i), Qt::ElideMiddle, 132))
            .arg(tile.box.width()).arg(tile.box.height()) : QString();
    auto message = !error.isEmpty() ? error :
        (a.normalized().localBoxes() != host.boxes ? label("Changes Mac display positions", "将调整 Mac 屏幕位置")
          : label("%1 crossings", "%1 段跨机边缘").arg(routes(a)));
    if (error.isEmpty() && busy && a.tiles.size() > 1 && i >= 0) {
      for (const auto &edge : a.contacts()) {
        if (edge.from != 0 || a.tiles.at(edge.to).local() || (i != 0 && i != edge.to))
          continue;
        const int length = edge.vertical() ? a.tiles[0].box.height() : a.tiles[0].box.width();
        const auto percent = qRound(100. * (edge.high - edge.low) / length);
        message = label("Main edge %1%", "主屏边缘 %1%").arg(percent);
        break;
      }
    }
    note->setText(detail.isEmpty() ? message : detail + QStringLiteral("     /     ") + message);
    auto palette = muted;
    if (!error.isEmpty())
      palette.setColor(QPalette::WindowText, dark ? QColor("#ffaaa0") : QColor("#af2919"));
    note->setPalette(palette);
    canvas->setAccessibleName(note->text());
  };
  canvas->showLayout(scene, names, m_clients);
  connect(row, &QPushButton::clicked, canvas, [canvas] { canvas->lineUp(false); });
  connect(column, &QPushButton::clicked, canvas, [canvas] { canvas->lineUp(true); });
  connect(undo, &QPushButton::clicked, canvas, &DisplayCanvas::undo);
  connect(redo, &QPushButton::clicked, canvas, &DisplayCanvas::redo);
  connect(reset, &QPushButton::clicked, canvas, &DisplayCanvas::reset);
  connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
  connect(done, &QPushButton::clicked, &dialog, &QDialog::accept);
  canvas->setFocus();
  if (dialog.exec() != QDialog::Accepted)
    return;
  if (!useSaved && mode.size() == 2 && canvas->arrangement() == scene && clients.size() == 1)
    return;
  const auto result = canvas->arrangement().normalized();
  if (result.issue() != ScreenLayout::Issue::None || (mode == "free" && result.encode() ==
      Settings::value(Settings::Server::ScreenMap).toString()))
    return;
  auto failed = [&] {
    QMessageBox::warning(this, dialog.windowTitle(),
                         label("Displays or clients changed. Check the layout before retrying.",
                               "显示器或客户端已变化，请核对布局后重试。"));
    refresh();
  };
  if (!host.matches(snapshot(), host.boxes) || clients != peers()) {
    failed();
    return;
  }
  auto save = [&] {
    Settings::setValue(Settings::Server::ScreenMap, result.encode());
    Settings::setValue(Settings::Server::DisplayCorner, QStringLiteral("free"));
    refresh();
    m_restart();
  };
  const auto target = result.localBoxes();
  if (target == host.boxes) {
    save();
    return;
  }
  if (!moveDisplays(host, target, kCGConfigureForSession)) {
    failed();
    return;
  }
  QMessageBox confirm(QMessageBox::Question, dialog.windowTitle(),
                      label("Keep this arrangement?", "保留新的屏幕排列？"), QMessageBox::NoButton, this);
  // Native alerts take a snapshot of the message when opened. A Qt dialog
  // keeps the remaining-time label live as the revert timer counts down.
  confirm.setOption(QMessageBox::Option::DontUseNativeDialog, true);
  auto keep = confirm.addButton(label("Keep", "保留"), QMessageBox::AcceptRole);
  auto revert = confirm.addButton(label("Restore", "恢复原位"), QMessageBox::RejectRole);
  confirm.setDefaultButton(revert);
  QTimer timer;
  int remaining = 15;
  auto countdown = [&] {
    confirm.setInformativeText(label("Restoring in %1 seconds", "%1 秒后将自动恢复").arg(remaining));
    if (remaining-- <= 0)
      confirm.reject();
  };
  connect(&timer, &QTimer::timeout, &confirm, countdown);
  countdown();
  timer.start(1000);
  confirm.exec();
  timer.stop();
  if (!host.matches(snapshot(), target)) {
    // A hotplug or another app can supersede the temporary preview.
    failed();
  } else if (confirm.clickedButton() == keep && clients == peers()) {
    if (moveDisplays(host, target, kCGConfigurePermanently))
      save();
    else {
      moveDisplays(host, host.boxes, kCGConfigureForSession);
      failed();
    }
  } else if (!moveDisplays(host, host.boxes, kCGConfigureForSession)) {
    failed();
  }
  refresh();
}

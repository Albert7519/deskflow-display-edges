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
#include <cmath>

using namespace deskflow::server;

namespace {
QString label(const char *en, const char *zh)
{
  return QString::fromUtf8(I18N::currentLanguage().startsWith("zh") ? zh : en);
}

QRectF rect(const Display &d)
{
  return {double(d.x.begin), double(d.y.begin), double(d.x.end - d.x.begin), double(d.y.end - d.y.begin)};
}

QString displayName(const Display &d)
{
  for (const auto *screen : QGuiApplication::screens()) {
    if (screen->geometry().topLeft() == rect(d).topLeft())
      return screen->name();
  }
  return label("Mac display", "Mac 屏幕");
}

struct Seam
{
  CGDirectDisplayID id;
  int x;
  int y;
  int height;
  int laptopHeight;
  int index;
  CGDirectDisplayID mainId;
  int width;
  int mainWidth;

  bool matches(const std::optional<Seam> &now, QPoint expected) const;
};

bool Seam::matches(const std::optional<Seam> &now, QPoint expected) const
{
  return now && now->id == id && now->mainId == mainId && now->x == expected.x() && now->y == expected.y() &&
         now->mainWidth == mainWidth && now->height == height && now->laptopHeight == laptopHeight && now->width == width;
}

// The adjustable seam is intentionally limited to side-by-side displays.
// More complex topologies remain under the macOS display settings.
std::optional<Seam> seam(const DisplayEdges &geometry, const QString &corner)
{
  if (geometry.displays.size() != 2 || corner.isEmpty())
    return {};
  CGDirectDisplayID ids[2]{};
  uint32_t count = 0;
  if (CGGetActiveDisplayList(2, ids, &count) != kCGErrorSuccess || count != 2)
    return {};
  auto main = CGMainDisplayID();
  auto other = ids[0] == main ? ids[1] : ids[0];
  const CGRect a = CGDisplayBounds(main);
  const CGRect b = CGDisplayBounds(other);
  if ((CGRectGetMaxX(a) != b.origin.x && CGRectGetMaxX(b) != a.origin.x) ||
      a.origin.y != 0 || CGDisplayIsInMirrorSet(other))
    return {};
  for (int i = 0; i < 2; ++i) {
    if (geometry.displays[i].x.begin == b.origin.x && geometry.displays[i].y.begin == b.origin.y)
      return Seam{other, int(b.origin.x), int(b.origin.y), int(a.size.height), int(b.size.height), i,
                  main, int(b.size.width), int(a.size.width)};
  }
  return {};
}

void drawArrangement(DisplayCanvas *canvas, const Seam &s, const DisplayEdges &geometry, const QString &corner,
                     const QString &peer, bool online)
{
  auto name = [&](int index, CGDirectDisplayID id) {
    if (CGDisplayIsBuiltin(id))
      return label("Built-in Display", "Mac 内屏");
    return displayName(geometry.displays.at(index));
  };
  const int cut = corner.startsWith('N') ? s.y : s.y + s.laptopHeight;
  canvas->showArrangement({{s.mainWidth, s.height}, {s.width, s.laptopHeight}, corner, cut},
                          name(1 - s.index, s.mainId), name(s.index, s.id), peer, online);
}

bool moveDisplay(const Seam &s, QPoint origin, CGConfigureOption scope)
{
  CGDisplayConfigRef changes = nullptr;
  if (CGBeginDisplayConfiguration(&changes) != kCGErrorSuccess)
    return false;
  if (CGConfigureDisplayOrigin(changes, s.id, origin.x(), origin.y()) != kCGErrorSuccess) {
    CGCancelDisplayConfiguration(changes);
    return false;
  }
  return CGCompleteDisplayConfiguration(changes, scope) == kCGErrorSuccess;
}
} // namespace

EdgePanel::EdgePanel(QWidget *parent, std::function<void()> restart) : QWidget(parent), m_restart(std::move(restart))
{
  auto layout = new QVBoxLayout(this);
  layout->setContentsMargins(4, 6, 4, 5);
  layout->setSpacing(7);
  auto toolbar = new QHBoxLayout();
  auto title = new QLabel(label("Client position", "客户端位置"), this);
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
  connect(m_adjust, &QPushButton::clicked, this, &EdgePanel::adjustSeam);
  connect(m_mode, &QComboBox::activated, this, [this](int) {
    if (Settings::value(Settings::Server::DisplayCorner).toString() == m_mode->currentData().toString())
      return;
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

QString EdgePanel::peerName() const
{
  auto names = Settings::knownComputers();
  names.removeAll(Settings::value(Settings::Core::ComputerName).toString());
  return names.size() == 1 ? names.front() : QString{};
}

void EdgePanel::setClients(const QStringList &clients)
{
  m_clients = clients;
  refresh();
}

void EdgePanel::refresh()
{
  const auto peer = peerName();
  const auto corner = peer.isEmpty() ? QString() : m_mode->currentData().toString();
  const auto geometry = primaryDisplayEdges();
  const auto plan = geometry.plan(corner.toStdString());
  m_mode->setEnabled(!peer.isEmpty());
  const auto pair = seam(geometry, corner);
  m_adjust->setEnabled(pair.has_value());
  if (pair && plan && plan->horizontal && plan->vertical && (pair->x > 0) == plan->right)
    drawArrangement(m_map, *pair, geometry, corner, peer, m_clients.contains(peer));
  else
    m_map->showGrid(geometry, corner, peer, m_clients.contains(peer));
  if (peer.isEmpty()) {
    m_hint->setText(label("Pair one client to use automatic corners.", "配对一台客户端后，可开启自动跨屏布局。"));
  } else if (plan && plan->horizontal && plan->vertical) {
    const auto source = std::find_if(geometry.displays.begin(), geometry.displays.end(), [&](const Display &d) {
      const bool touches = plan->right ? d.x.end == plan->peer.x.begin : d.x.begin == plan->peer.x.end;
      return touches && d.y.begin <= plan->peer.y.begin && d.y.end >= plan->peer.y.end;
    });
    const auto height = source == geometry.displays.end() ? 0 : source->y.end - source->y.begin;
    const int share = plan->sidePercent(height);
    const auto side = plan->right ? label("right", "右") : label("left", "左");
    const auto end = plan->top ? label("top", "上") : label("bottom", "下");
    const auto screen = source == geometry.displays.end() ? label("Mac display", "本机屏幕") : displayName(*source);
    m_hint->setText(label("%1 · %2 edge, %3 %4%   /   Other display · %3 edge",
                          "从 %1 %2侧%3方 %4% 或另一块屏幕的%3边缘进入客户端").arg(screen, side, end).arg(share));
  } else if (plan) {
    const auto side = plan->vertical ? (plan->top ? label("top", "上") : label("bottom", "下"))
                                     : (plan->right ? label("right", "右") : label("left", "左"));
    m_hint->setText(label("Single path via the %1 edge. Two paths resume when the corner is open.",
                          "当前从%1边缘切换。屏幕排列留出空角后，自动恢复双向入口。").arg(side));
  } else {
    m_hint->setText(label("Using the regular server layout. Choose a corner above for automatic routing.",
                          "正在使用服务器原有布局。选择客户端所在的角落即可自动匹配屏幕边缘。"));
  }
}

void EdgePanel::adjustSeam()
{
  const auto corner = m_mode->currentData().toString();
  auto geometry = primaryDisplayEdges();
  const auto saved = seam(geometry, corner);
  if (!saved)
    return;
  const auto original = *saved;
  QDialog dialog(window(), Qt::Sheet);
  dialog.setObjectName("arrangeDisplays");
  dialog.setWindowTitle(label("Screen layout", "屏幕布局"));
  dialog.setWindowModality(Qt::WindowModal);
  dialog.resize(684, 486);
  auto layout = new QVBoxLayout(&dialog);
  layout->setContentsMargins(20, 18, 20, 18);
  layout->setSpacing(0);
  auto title = new QLabel(dialog.windowTitle(), &dialog);
  auto heading = title->font();
  heading.setPixelSize(18);
  heading.setWeight(QFont::DemiBold);
  title->setFont(heading);
  auto header = new QHBoxLayout;
  header->addWidget(title);
  header->addStretch();
  auto equal = new QPushButton(label("Split evenly", "均分边缘"), &dialog);
  equal->setAutoDefault(false);
  header->addWidget(equal);
  layout->addLayout(header);
  layout->addSpacing(3);
  auto info = new QLabel(label("Drag displays to arrange them. Arrows show where the pointer crosses between computers.",
                               "拖动屏幕调整位置，双向箭头标出跨电脑的入口。按住 Option 可暂停吸附。"), &dialog);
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
  auto note = new QLabel(&dialog);
  note->setObjectName("splitNote");
  note->setTextFormat(Qt::PlainText);
  note->setIndent(0);
  auto small = note->font();
  small.setPixelSize(12);
  note->setFont(small);
  note->setPalette(muted);
  actions->addWidget(note);
  actions->addStretch(1);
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
  equal->setStyleSheet(buttons);
  cancel->setStyleSheet(buttons);
  done->setStyleSheet(buttons + QStringLiteral(
      "QPushButton { background: #3266de; color: white; font-weight: 600; }"
      "QPushButton:hover { background: #4677ea; } QPushButton:pressed { background: #2752c0; }"
  ));
  actions->addWidget(cancel);
  actions->addWidget(done);
  layout->addLayout(actions);
  canvas->changed = [&] {
    const auto a = canvas->arrangement();
    const auto side = a.right() ? label("Right", "右侧") : label("Left", "左侧");
    const auto end = a.top() ? label("upper", "上部") : label("lower", "下部");
    const int pct = a.share();
    const auto value = pct > 0 && pct < 100
        ? label("%1 edge  ·  %2 %3%", "主屏%1  ·  %2 %3% 通往客户端").arg(side, end).arg(pct)
        : label("Single edge", "单边连接");
    note->setText(value);
    canvas->setAccessibleName(label("Display arrangement, ", "屏幕排列，") + value);
    equal->setEnabled(a.cut != a.main.height() / 2);
  };
  drawArrangement(canvas, original, geometry, corner, peerName(), m_clients.contains(peerName()));
  connect(equal, &QPushButton::clicked, canvas, &DisplayCanvas::centerSplit);
  connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
  connect(done, &QPushButton::clicked, &dialog, &QDialog::accept);
  canvas->setFocus();
  if (dialog.exec() != QDialog::Accepted)
    return;
  const auto result = canvas->arrangement();
  const auto target = result.origin();
  const QPoint before(original.x, original.y);
  if (target == before && result.corner == corner)
    return;
  auto failed = [&] {
    QMessageBox::warning(this, window()->windowTitle(),
                         label("Check the current arrangement in macOS Displays before retrying.",
                               "显示器排列已变化或调整失败。请在系统设置的「显示器」里核对后重试。"));
  };
  const auto current = seam(primaryDisplayEdges(), corner);
  if (!original.matches(current, before) || !moveDisplay(original, target, kCGConfigureForSession)) {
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
  // A hotplug or a concurrent change in System Settings supersedes our preview.
  if (!original.matches(seam(primaryDisplayEdges(), result.corner), target)) {
    failed();
  } else if (confirm.clickedButton() == keep) {
    if (!moveDisplay(original, target, kCGConfigurePermanently)) {
      moveDisplay(original, before, kCGConfigureForSession);
      failed();
    } else if (result.corner != corner) {
      Settings::setValue(Settings::Server::DisplayCorner, result.corner);
      m_mode->setCurrentIndex(m_mode->findData(result.corner));
      m_restart();
    }
  } else if (!moveDisplay(original, before, kCGConfigureForSession)) {
    failed();
  }
  refresh();
}

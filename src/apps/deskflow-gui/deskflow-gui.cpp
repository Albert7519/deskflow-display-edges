// Modified for Deskflow Edges by Albert7519 on 2026-12-27.
/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2024 Chris Rizzitello <sithord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "common/Constants.h"
#include "common/ExitCodes.h"
#include "common/I18N.h"
#include "common/PlatformInfo.h"
#include "common/UrlConstants.h"
#include "common/VersionInfo.h"
#include "gui/Diagnostic.h"
#include "gui/MainWindow.h"
#include "gui/Messages.h"
#include "gui/StyleUtils.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QLabel>
#include <QVBoxLayout>
#include <QDir>
#include <QPushButton>
#include <QTimer>
#include <QCommandLineParser>
#include <QLocalSocket>
#include <QMessageBox>
#include <QSharedMemory>

#if defined(Q_OS_MACOS)
#include <Carbon/Carbon.h>
#include <cstdlib>
#endif

#if defined(Q_OS_UNIX) && defined(QT_DEBUG)
#include <QLoggingCategory>
#endif

#if !defined(Q_OS_MACOS) && !defined(Q_OS_WIN)
#include "platform/XDGPortalRegistry.h"
#endif

using namespace deskflow::gui;

#if defined(Q_OS_MACOS)
bool checkMacAssistiveDevices();
#endif

const static auto kHeader = QStringLiteral("%1: %2\n").arg(kAppName, kDisplayVersion);

int main(int argc, char *argv[])
{
#if defined(Q_OS_UNIX) && defined(QT_DEBUG)
  // Fixes Fedora bug where qDebug() messages aren't printed.
  QLoggingCategory::setFilterRules(QStringLiteral("*.debug=true\nqt.*=false"));
#endif

#if !defined(Q_OS_MACOS) && !defined(Q_OS_WIN)
  if (QT_VERSION < QT_VERSION_CHECK(6, 10, 0))
    deskflow::platform::setAppId();
#endif

  QCoreApplication::setApplicationName(kAppName);
  QCoreApplication::setOrganizationName(kAppName);
  QCoreApplication::setApplicationVersion(kVersion);
  QCoreApplication::setOrganizationDomain(kOrgDomain); // used in prefix, can't be a url
  QGuiApplication::setDesktopFileName(kRevFqdnName);

#ifdef Q_OS_MACOS
  // The desktop core inherits these paths. Keep the stock app independent.
  const auto profile = QDir::homePath() + QStringLiteral("/Library/Application Support/Deskflow Edges");
  if (qEnvironmentVariableIsEmpty("XDG_CONFIG_HOME"))
    qputenv("XDG_CONFIG_HOME", profile.toUtf8());
  if (qEnvironmentVariableIsEmpty("XDG_STATE_HOME"))
    qputenv("XDG_STATE_HOME", profile.toUtf8());
#endif
  QApplication app(argc, argv);
#ifdef Q_OS_MACOS
  app.setApplicationDisplayName(QStringLiteral("Deskflow Edges"));
#endif

  // Ensure the I18N object is made before strings
  QTextStream(stdout) << "initial language: " << I18N::currentLanguage() << '\n';

  // Add Command Line Options
  auto helpOption = QCommandLineOption({"h", "help"}, "Display Help on the command line");
  auto versionOption = QCommandLineOption({"v", "version"}, "Display version information");
  auto resetOption = QCommandLineOption("reset", "Reset all settings");

  QCommandLineParser parser;
  parser.setSingleDashWordOptionMode(QCommandLineParser::ParseAsLongOptions);
  parser.addOption(helpOption);
  parser.addOption(versionOption);
  parser.addOption(resetOption);
#ifdef Q_OS_MACOS
  const QCommandLineOption checkAccess(
      "check-accessibility", "Report Accessibility status without prompting or starting the server"
  );
  parser.addOption(checkAccess);
#endif
  parser.parse(QCoreApplication::arguments());

  if (!parser.errorText().isEmpty()) {
    qCritical().noquote() << parser.errorText() << "\nUse --help for more information.";
    return s_exitArgs;
  }

  if (parser.isSet(helpOption)) {
    QTextStream(stdout) << kHeader << QStringLiteral("  %1\n\n").arg(kAppDescription)
                        << parser.helpText().replace(QApplication::applicationFilePath(), kAppId);
    return s_exitSuccess;
  }

  if (parser.isSet(versionOption)) {
    QTextStream(stdout) << kHeader << kCopyright << Qt::endl;
    return s_exitSuccess;
  }

#ifdef Q_OS_MACOS
  if (parser.isSet(checkAccess)) {
    const bool granted = AXIsProcessTrusted();
    QTextStream(stdout) << (granted ? "Accessibility granted" : "Accessibility required") << Qt::endl;
    return granted ? s_exitSuccess : 1;
  }
  // Keep the original server available while approving the new bundle.
  if (!checkMacAssistiveDevices())
    return 1;
#endif

  const auto shmId = QStringLiteral("%1-gui").arg(kAppId);
  // Create a shared memory segment with a unique key
  // This is to prevent a new instance from running if one is already running
  QSharedMemory sharedMemory(shmId);

  // Attempt to attach first and detach in order to clean up stale shm chunks
  // This can happen if the previous instance was killed or crashed
  if (sharedMemory.attach())
    sharedMemory.detach();

#if defined(Q_OS_MACOS)
  if (sharedMemory.attach()) {
    sharedMemory.detach();
    // Both variants share one desktop server. Do not start two cores.
    const bool zh = I18N::currentLanguage().startsWith("zh");
    QDialog wait;
    wait.setWindowTitle("Deskflow Edges");
    auto layout = new QVBoxLayout(&wait);
    layout->setContentsMargins(24, 18, 24, 18);
    auto note = new QLabel(zh ? "Deskflow 正在运行。退出原版后，预览版会自动启动。"
                              : "Quit the running copy of Deskflow to continue.", &wait);
    layout->addWidget(note);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &wait);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &wait, &QDialog::reject);
    layout->addWidget(buttons);
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &wait, [&] {
      if (!sharedMemory.attach())
        wait.accept();
      else
        sharedMemory.detach();
    });
    poll.start(800);
    if (wait.exec() != QDialog::Accepted)
      return s_exitDuplicate;
  }
#endif

  // If we can create 1 byte of SHM we are the only instance
  if (!sharedMemory.create(1)) {
    // Ping the running instance to have it show itself
    QLocalSocket socket;
    socket.connectToServer(shmId, QLocalSocket::ReadOnly);
    if (!socket.waitForConnected()) {
      // If we can't connect to the other instance tell the user its running.
      // This should never happen but just incase we should show something
      QMessageBox::information(nullptr, kAppName, QObject::tr("%1 is already running").arg(kAppName));
    }
    socket.disconnectFromServer();
    return s_exitDuplicate;
  }

  if (!deskflow::platform::isMac() && qEnvironmentVariable("XDG_CURRENT_DESKTOP") != QLatin1String("KDE")) {
    QApplication::setStyle("fusion");
  }

  // Sets the fallback icon path and fallback theme
  updateIconTheme();

  qInstallMessageHandler(deskflow::gui::messages::messageHandler);
  qInfo("%s v%s", kAppName, kDisplayVersion);

#if defined(Q_OS_MACOS)

  if (app.applicationDirPath().startsWith("/Volumes/")) {
    QString msgBody = QStringLiteral(
        "Please drag %1 to the Applications folder, "
        "and open it from there."
    );
    QMessageBox::information(nullptr, kAppName, msgBody.arg(kAppName));
    return 1;
  }
#endif

  // --no-reset
  if (parser.isSet(resetOption)) {
    diagnostic::clearSettings(false);
  }

  MainWindow mainWindow;
  mainWindow.open();

  return QApplication::exec();
}

#if defined(Q_OS_MACOS)
bool checkMacAssistiveDevices()
{
  // new in mavericks, applications are trusted individually
  // with use of the accessibility api. this call will show a
  // prompt which can show the security/privacy/accessibility
  // tab, with a list of allowed applications. deskflow should
  // show up there automatically, but will be unchecked.

  if (AXIsProcessTrusted()) {
    return true;
  }

  const void *keys[] = {kAXTrustedCheckOptionPrompt};
  const void *trueValue[] = {kCFBooleanTrue};
  CFDictionaryRef options = CFDictionaryCreate(nullptr, keys, trueValue, 1, nullptr, nullptr);

  bool result = AXIsProcessTrustedWithOptions(options);
  CFRelease(options);
  if (result)
    return true;

  const bool zh = I18N::currentLanguage().startsWith("zh");
  QDialog dialog;
  dialog.setWindowTitle("Deskflow Edges");
  dialog.setMinimumWidth(440);
  auto layout = new QVBoxLayout(&dialog);
  layout->setContentsMargins(24, 20, 24, 20);
  layout->setSpacing(15);
  auto title = new QLabel(zh ? "需要辅助功能权限" : "Accessibility permission required", &dialog);
  auto font = title->font();
  font.setWeight(QFont::DemiBold);
  font.setPointSize(17);
  title->setFont(font);
  layout->addWidget(title);
  auto note = new QLabel(
      zh ? "请在「隐私与安全性 → 辅助功能」中允许 Deskflow Edges 控制键盘和鼠标。授权后会自动继续。"
         : "Enable Deskflow Edges in Privacy & Security → Accessibility to share your keyboard and mouse. "
           "Setup continues automatically.", &dialog);
  note->setWordWrap(true);
  layout->addWidget(note);
  auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
  auto open = buttons->addButton(zh ? "打开系统设置" : "Open System Settings", QDialogButtonBox::ActionRole);
  QObject::connect(open, &QPushButton::clicked, &dialog, [] {
    QDesktopServices::openUrl(QUrl("x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"));
  });
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, &dialog, [&dialog] {
    if (AXIsProcessTrusted())
      dialog.accept();
  });
  timer.start(750);
  return dialog.exec() == QDialog::Accepted && AXIsProcessTrusted();
}
#endif

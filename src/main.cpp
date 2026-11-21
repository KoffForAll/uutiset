// uutiset — a keyboard-first reader for Finnish and world news feeds.

#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("uutiset");
    app.setApplicationVersion("0.1.0");

    // Matches the window to uutiset.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon.
    app.setDesktopFileName("uutiset");
    app.setWindowIcon(QIcon::fromTheme("uutiset"));

    QQuickStyle::setStyle("Material");

    // Headlines and the read markers live in one state directory, and the
    // language override sits beside them so `--demo` never touches the real
    // reading history. UUTISET_STATE_DIR is what the tests and the screenshot
    // harness point at a temporary directory.
    QString stateDirectory = qEnvironmentVariable("UUTISET_STATE_DIR");
    if (stateDirectory.isEmpty())
        stateDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(stateDirectory);

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator({}, QStringLiteral(":/i18n"), stateDirectory + "/language");
    app.installTranslator(&translator);

    Theme theme;
    Backend backend(stateDirectory);

    // --demo fills the window with made-up headlines for screenshots and for
    // trying the layout without a network.
    const bool demo = app.arguments().contains(QStringLiteral("--demo"));
    if (demo)
        backend.loadDemo();

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    // The phone has no room for a list beside a reading pane, so it gets the
    // one-column window. Everything below the QML is the same code.
    // UUTISET_MOBILE=1 loads that same phone window on the desktop, which is
    // how the mobile layout gets checked without an Android device.
#ifdef Q_OS_ANDROID
    engine.load(QUrl("qrc:/MobileMain.qml"));
#else
    const bool mobile = !qEnvironmentVariable("UUTISET_MOBILE").isEmpty()
        && qEnvironmentVariable("UUTISET_MOBILE") != "0";
    engine.load(QUrl(mobile ? "qrc:/MobileMain.qml" : "qrc:/Main.qml"));
#endif
    if (engine.rootObjects().isEmpty())
        return 1;

    // Fetching starts once the window is up, so the list shows the cached
    // headlines immediately instead of waiting on the network.
    if (!demo)
        QTimer::singleShot(0, &backend, &Backend::refresh);

    return app.exec();
}

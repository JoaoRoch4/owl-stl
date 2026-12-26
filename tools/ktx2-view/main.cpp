// SPDX-License-Identifier: BSD-3-Clause
// owl-ktx2-view <file.ktx2>...: what is in a KTX2 file, in a window of the
// library's own (Owl.Controls).
#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QTranslator>
#include <array>

int main(int argc, char* argv[]) {
  const QGuiApplication app(argc, argv);
  QGuiApplication::setOrganizationName(QStringLiteral("Rocha"));
  QGuiApplication::setApplicationName(QStringLiteral("owl-ktx2-view"));
  QQuickStyle::setStyle(QStringLiteral("Material"));

  // Its words and the library's.
  std::array<QTranslator, 2> translators;
  constexpr std::array kWords{"ktx2view", "owlui"};
  for (std::size_t i = 0; i < kWords.size(); ++i) {
    if (translators.at(i).load(QLocale(), QString::fromLatin1(kWords.at(i)),
                               QStringLiteral("_"), QStringLiteral(":/i18n"))) {
      QGuiApplication::installTranslator(&translators.at(i));
    }
  }

  QQmlApplicationEngine engine;
  engine.setInitialProperties(
      {{QStringLiteral("files"), QGuiApplication::arguments().mid(1)}});
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
      [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
  engine.loadFromModule("Owl.Ktx2View", "Main");
  return QGuiApplication::exec();
}

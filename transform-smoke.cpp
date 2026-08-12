/** @fileoverview Tests monitor geometry and Wayland buffer orientation. */
#include "transform-smoke.hpp"

#include "capture.hpp"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QVector>

#include <wayland-client-protocol.h>

namespace {
/** Writes an executable helper used to replace an external command. */
bool writeExecutable(const QString &path, const QByteArray &contents) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly) ||
      file.write(contents) != contents.size())
    return false;
  file.close();
  return QFile::setPermissions(path, QFileDevice::ReadOwner |
                                         QFileDevice::WriteOwner |
                                         QFileDevice::ExeOwner);
}

/** Creates a small image whose red channel stores easy-to-check values. */
QImage indexedImage(const QVector<QVector<int>> &rows) {
  QImage image(rows.constFirst().size(), rows.size(), QImage::Format_RGB32);
  for (int y = 0; y < rows.size(); ++y) {
    for (int x = 0; x < rows.at(y).size(); ++x)
      image.setPixelColor(x, y, QColor(rows.at(y).at(x), 0, 0));
  }
  return image;
}
} // namespace

bool runTransformSmoke(QString &error) {
  QTemporaryDir fakeCommands;
  if (!fakeCommands.isValid()) {
    error = QStringLiteral("Could not create transform-test directory");
    return false;
  }
  const QString fakeNiri =
      QDir(fakeCommands.path()).filePath(QStringLiteral("niri"));
  const QString fakeGrim =
      QDir(fakeCommands.path()).filePath(QStringLiteral("grim"));
  // niri reports rotated outputs with the logical block already swapped —
  // the transform string is informational here, but faking each quarter-turn
  // spelling still proves the parser takes geometry from `logical` and the
  // pixel size from the (unswapped) mode.
  const QByteArray niriScript = QByteArrayLiteral(
      "#!/usr/bin/env bash\n"
      "set -euo pipefail\n"
      "if [[ \"$*\" == *\"focused-output\"* ]]; then\n"
      "  printf '{\"name\":\"TEST-ROTATED\","
      "\"modes\":[{\"width\":300,\"height\":200}],\"current_mode\":0,"
      "\"logical\":{\"x\":0,\"y\":0,\"width\":200,\"height\":300,"
      "\"scale\":1.0,\"transform\":\"%s\"}}\\n' "
      "\"$OMASNAP_TEST_TRANSFORM\"\n"
      "else\n"
      "  printf 'null\\n'\n"
      "fi\n");
  const QByteArray grimScript =
      QByteArrayLiteral("#!/usr/bin/env bash\n"
                        "set -euo pipefail\n"
                        "cp -- \"$OMASNAP_TEST_PPM\" \"${@: -1}\"\n");
  if (!writeExecutable(fakeNiri, niriScript) ||
      !writeExecutable(fakeGrim, grimScript)) {
    error = QStringLiteral("Could not create transform-test commands");
    return false;
  }
  QImage rotatedSource(300, 200, QImage::Format_RGB32);
  rotatedSource.fill(QColor(QStringLiteral("#123456")));
  const QString ppmPath =
      QDir(fakeCommands.path()).filePath(QStringLiteral("source.ppm"));
  if (!rotatedSource.save(ppmPath, "PPM")) {
    error = QStringLiteral("Could not create transform-test capture");
    return false;
  }

  const QByteArray originalPath = qgetenv("PATH");
  qputenv("PATH", fakeCommands.path().toUtf8() + ':' + originalPath);
  qputenv("OMASNAP_TEST_PPM", ppmPath.toUtf8());
  const QByteArrayList quarterTurns{"90", "270", "Flipped90", "Flipped270"};
  for (const QByteArray &transform : quarterTurns) {
    qputenv("OMASNAP_TEST_TRANSFORM", transform);
    CaptureData rotatedCapture;
    if (!captureFocusedMonitor(rotatedCapture, error) ||
        rotatedCapture.monitor.geometry.size() != QSize(200, 300) ||
        rotatedCapture.preview.size() != QSize(200, 300)) {
      if (error.isEmpty())
        error = QStringLiteral("Quarter-turn monitor geometry was not swapped");
      qputenv("PATH", originalPath);
      qunsetenv("OMASNAP_TEST_PPM");
      qunsetenv("OMASNAP_TEST_TRANSFORM");
      return false;
    }
  }
  qputenv("PATH", originalPath);
  qunsetenv("OMASNAP_TEST_PPM");
  qunsetenv("OMASNAP_TEST_TRANSFORM");

  const QImage upright = indexedImage({{1, 2}, {3, 4}, {5, 6}});
  const QVector<QPair<std::uint32_t, QImage>> transformedImages{
      {WL_OUTPUT_TRANSFORM_NORMAL, upright},
      {WL_OUTPUT_TRANSFORM_90, indexedImage({{2, 4, 6}, {1, 3, 5}})},
      {WL_OUTPUT_TRANSFORM_180, indexedImage({{6, 5}, {4, 3}, {2, 1}})},
      {WL_OUTPUT_TRANSFORM_270, indexedImage({{5, 3, 1}, {6, 4, 2}})},
      {WL_OUTPUT_TRANSFORM_FLIPPED, indexedImage({{2, 1}, {4, 3}, {6, 5}})},
      {WL_OUTPUT_TRANSFORM_FLIPPED_90, indexedImage({{1, 3, 5}, {2, 4, 6}})},
      {WL_OUTPUT_TRANSFORM_FLIPPED_180, indexedImage({{5, 6}, {3, 4}, {1, 2}})},
      {WL_OUTPUT_TRANSFORM_FLIPPED_270, indexedImage({{6, 4, 2}, {5, 3, 1}})},
  };
  for (const auto &[transform, transformed] : transformedImages) {
    if (normalizeWaylandCapture(transformed, transform) != upright) {
      error = QStringLiteral("Captured Wayland buffer was not upright");
      return false;
    }
  }
  return true;
}

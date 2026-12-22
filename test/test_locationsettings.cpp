/*
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include <QPluginLoader>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTest>

#include "locationdaemonpositionresolver.h"
#include "pluginmanager.h"

// The system settings UI writes /var/lib/location/location.conf; locationd must follow it
class TestLocationSettings : public QObject {
    Q_OBJECT

private slots:
    void init();
    void noSettingsFile();
    void locationDisabled();
    void gpsDisabled();
    void otherProviderDisabled();
    void followsChanges();
    void clientLosesPosition_data();
    void clientLosesPosition();

private:
    void writeSettings(const QByteArray& content);
    bool providerActive();
    int positionFields(LocationDaemonPositionResolver& client);

    QTemporaryDir m_dir;
    QString m_settingsFile;
    QObject* m_provider = nullptr;
};

void TestLocationSettings::writeSettings(const QByteArray& content)
{
    // Replaced like GKeyFile does it in the settings UI
    QSaveFile file(m_settingsFile);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
    QVERIFY(file.commit());
}

bool TestLocationSettings::providerActive()
{
    return m_provider->property("active").toBool();
}

int TestLocationSettings::positionFields(LocationDaemonPositionResolver& client)
{
    int timestamp = 0;
    double latitude = 0.0;
    double longitude = 0.0;
    double altitude = 0.0;
    Accuracy accuracy;
    return client.GetPosition(timestamp, latitude, longitude, altitude, accuracy);
}

void TestLocationSettings::init()
{
    QVERIFY(m_dir.isValid());
    m_settingsFile = m_dir.filePath(QStringLiteral("location.conf"));
    QFile::remove(m_settingsFile);
    qputenv("LOCATIOND_SETTINGS_FILE", m_settingsFile.toLocal8Bit());

    // PluginManager gets the same instance from its own QPluginLoader
    QPluginLoader loader(QStringLiteral(FAKE_PLUGIN_DIR "/libgps.so"));
    m_provider = loader.instance();
    QVERIFY2(m_provider, qPrintable(loader.errorString()));
    qobject_cast<ILocationProvider*>(m_provider)->setActive(false);
}

void TestLocationSettings::noSettingsFile()
{
    PluginManager manager;
    manager.loadPlugins(QStringLiteral(FAKE_PLUGIN_DIR));
    manager.setActive(true);

    QVERIFY(providerActive());
    QVERIFY(manager.bestProvider());
    QVERIFY(manager.hasPosition());
}

void TestLocationSettings::locationDisabled()
{
    writeSettings("[location]\nenabled=false\ngps\\enabled=true\n");

    PluginManager manager;
    manager.loadPlugins(QStringLiteral(FAKE_PLUGIN_DIR));
    manager.setActive(true);

    QVERIFY(!providerActive());
    QVERIFY(!manager.bestProvider());
    QVERIFY(!manager.hasPosition());
}

void TestLocationSettings::gpsDisabled()
{
    writeSettings("[location]\nenabled=true\ngps\\enabled=false\n");

    PluginManager manager;
    manager.loadPlugins(QStringLiteral(FAKE_PLUGIN_DIR));
    manager.setActive(true);

    QVERIFY(!providerActive());
    QVERIFY(!manager.bestProvider());
}

void TestLocationSettings::otherProviderDisabled()
{
    writeSettings("[location]\nenabled=true\ngps\\enabled=true\nmls\\enabled=false\n");

    PluginManager manager;
    manager.loadPlugins(QStringLiteral(FAKE_PLUGIN_DIR));
    manager.setActive(true);

    QVERIFY(providerActive());
    QVERIFY(manager.bestProvider());
}

void TestLocationSettings::followsChanges()
{
    writeSettings("[location]\nenabled=true\ngps\\enabled=true\n");

    PluginManager manager;
    manager.loadPlugins(QStringLiteral(FAKE_PLUGIN_DIR));
    manager.setActive(true);
    QVERIFY(providerActive());
    QVERIFY(manager.hasPosition());

    writeSettings("[location]\nenabled=false\ngps\\enabled=true\n");
    QTRY_VERIFY(!providerActive());
    QVERIFY(!manager.bestProvider());
    QVERIFY(!manager.hasPosition());

    writeSettings("[location]\nenabled=true\ngps\\enabled=true\n");
    QTRY_VERIFY(providerActive());
    QVERIFY(manager.bestProvider());
    QVERIFY(manager.hasPosition());

    writeSettings("[location]\nenabled=true\ngps\\enabled=false\n");
    QTRY_VERIFY(!providerActive());
    QVERIFY(!manager.bestProvider());
}

void TestLocationSettings::clientLosesPosition_data()
{
    QTest::addColumn<QByteArray>("settings");
    QTest::newRow("location off") << QByteArray("[location]\nenabled=false\ngps\\enabled=true\n");
    QTest::newRow("gps off") << QByteArray("[location]\nenabled=true\ngps\\enabled=false\n");
}

// A GeoClue client must not get the position it saw before the switch went off
void TestLocationSettings::clientLosesPosition()
{
    QFETCH(QByteArray, settings);
    writeSettings("[location]\nenabled=true\ngps\\enabled=true\n");

    PluginManager manager;
    manager.loadPlugins(QStringLiteral(FAKE_PLUGIN_DIR));
    LocationDaemonPositionResolver client(&manager);
    client.PositionStart();
    QVERIFY(positionFields(client) != 0);

    writeSettings(settings);
    QTRY_VERIFY(!providerActive());
    QCOMPARE(positionFields(client), 0);
}

QTEST_GUILESS_MAIN(TestLocationSettings)
#include "test_locationsettings.moc"

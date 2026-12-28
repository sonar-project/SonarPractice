#ifndef TST_APPSETTINGSTEST_H
#define TST_APPSETTINGSTEST_H

#include <QObject>
#include <QTest>

class TestAppSettings : public QObject {
    Q_OBJECT

  private slots:
    void init();
    void cleanup();

    void testDefaultManagedStorageNotSongsFolder();
    void testManagedStorageRootNotPersistedByEnsureDefaults();
    // Disabled – very important for later versions, but not yet relevant.
    // void testLegacyManagedStorageRootMigration();
    void testCreateStorageDirectory();
    void testAllowedExtensionsFromSettings();
    void testMediaKindResolvedFromSettings();
    void testMidiExtensionIsNotAudio();
    void testFileDialogFiltersGenerated();
    void testStorageStrategyRoundtrip();
    void testCustomExtensionsOverrideDefaults();
    void testResetExtensionCategoriesToDefaults();
    void testDatabaseExistsReflectsFile();
    void testUiLanguageRoundtrip();
    void testUiLanguageEmptyWhenUnset();
    void testLegacyUiLanguageMigration();
    void testSoundFontPathDefaultsToBuiltIn();
    void testSoundFontPathRoundtrip();
    void testInvalidSoundFontExtensionRejected();
    void testUsesBuiltInWhenSoundFontFileMissing();
    void testSoundFontDirectoryUsesAppData();
    void testInstallSoundFontCopiesAndKeepsSource();
    void testInstallSoundFontReplacesPreviousCopy();
    void testInstallSoundFontRejectsInvalidOrMissing();
    void testLocalPathFromUrl();

  private:
    QString m_settingsPath;
};

#endif // TST_APPSETTINGSTEST_H

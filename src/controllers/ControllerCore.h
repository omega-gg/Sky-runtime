//=================================================================================================
/*
    Copyright (C) 2015-2026 Sky kit authors. <http://omega.gg/Sky>

    Author: Benjamin Arnaud. <http://bunjee.me> <bunjee@omega.gg>

    This file is part of the Sky kit runtime.

    - GNU Lesser General Public License Usage:
    This file may be used under the terms of the GNU Lesser General Public License version 3 as
    published by the Free Software Foundation and appearing in the LICENSE.md file included in the
    packaging of this file. Please review the following information to ensure the GNU Lesser
    General Public License requirements will be met: https://www.gnu.org/licenses/lgpl.html.

    - Private License Usage:
    Sky kit licensees holding valid private licenses may use this file in accordance with the
    private license agreement provided with the Software or, alternatively, in accordance with the
    terms contained in written agreement between you and Sky kit authors. For further information
    contact us at contact@omega.gg.
*/
//=================================================================================================

#ifndef CONTROLLERCORE_H
#define CONTROLLERCORE_H

// Qt includes
#include <QImage>
#include <QVariant>
#include <QFileInfo>
#ifdef QT_4
#include <QColor>
#endif

// Sk includes
#include <WController>
#include <WBashManager>
#include <WFileWatcher>

// Application includes
#include <DataLocal>

// Defines
#define core ControllerCore::instance()

// Forward declarations
class QTranslator;
#ifdef QT_4
class QGraphicsObject;
class QDeclarativeItem;
#else
class QQuickItem;
#endif
class WControllerFileReply;
class WWindow;
class WCache;
class WBackendIndex;
class WDeclarativeImage;
class WDeclarativePlayer;
class DataOnline;
class DataScript;

#ifdef QT_4
typedef QDeclarativeItem QQuickItem;
#endif

//-------------------------------------------------------------------------------------------------
// ControllerCoreItem
//-------------------------------------------------------------------------------------------------

struct ControllerCoreItem
{
    QString fileName;
    QString name;
};

//-------------------------------------------------------------------------------------------------
// ControllerCoreFile
//-------------------------------------------------------------------------------------------------

struct ControllerCoreFile
{
    QString origin;
    QString target;
};

//-------------------------------------------------------------------------------------------------
// ControllerCore
//-------------------------------------------------------------------------------------------------

class ControllerCore : public WController
{
    Q_OBJECT

    Q_ENUMS(CheckState)

#ifdef SK_DESKTOP
    Q_PROPERTY(QString argument READ argument CONSTANT)

    Q_PROPERTY(QStringList arguments READ arguments CONSTANT)
#endif

    Q_PROPERTY(int code READ code WRITE setCode)

    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged)

    Q_PROPERTY(QString path READ path NOTIFY sourceChanged)

    Q_PROPERTY(QString pathBin   READ pathBin   CONSTANT)
    Q_PROPERTY(QString pathShots READ pathShots CONSTANT)

    Q_PROPERTY(int count READ count NOTIFY sourceChanged)

    Q_PROPERTY(QString name READ name NOTIFY sourceChanged)

    Q_PROPERTY(int libraryCount READ libraryCount NOTIFY libraryLoaded)

    Q_PROPERTY(QStringList recents READ recents NOTIFY recentsChanged)

#if defined(SK_DESKTOP) && defined(SK_CONSOLE) == false
    Q_PROPERTY(bool associateSky READ associateSky WRITE setAssociateSky
               NOTIFY associateSkyChanged)
#endif

public: // Enums
    enum CheckState
    {
        StateDefault,
        StateCheck,
        StateInstall,
        StateRemove,
        StateInvalid,
        StateValid
    };

private:
    ControllerCore();

public: // Interface
#ifdef SK_DESKTOP
    Q_INVOKABLE int applyArguments(int & argc, char ** argv);
#endif

    Q_INVOKABLE void load();

    Q_INVOKABLE DataScript * loadScript(const QString & fileName);

    Q_INVOKABLE void loadLibrary();

    Q_INVOKABLE void reloadScript(int index);

    // QVariantList contains: bool ok, QString log.
    Q_INVOKABLE QVariantList installArchive(const QString & fileName, const QString & name);

    Q_INVOKABLE QVariantMap bash(const QString     & fileName,
                                 const QStringList & arguments = QStringList());

    // NOTE: This returns an id that's useful for the bashComplete signal and -1 on error.
    Q_INVOKABLE QVariantMap bashAsync(const QString     & fileName,
                                      const QStringList & arguments = QStringList());

    // NOTE: Stop the current sequential bash script.
    Q_INVOKABLE bool bashSkip();

    // NOTE: Stop an asynchronous bash script based on its id. -1 stops everything.
    Q_INVOKABLE bool bashStop(int id);

    // NOTE: Stop everything bash, asynchronous or not.
    Q_INVOKABLE void bashClear();

    Q_INVOKABLE QString resolveScript(const QString & source) const;
    Q_INVOKABLE QString resolveBash  (const QString & source) const;

    Q_INVOKABLE bool render(const QString      & fileName,
                            const QVariantList & items,
                            qreal                x,
                            qreal                y,
                            qreal                width,
                            qreal                height,
                            qreal                scale,
                            qreal                upscale      = 1.0,
                            const QColor       & background   = Qt::transparent,
                            bool                 asynchronous = true);

    Q_INVOKABLE bool renderBox(const QString      & fileName,
                               const QVariantList & items,
                               qreal                x,
                               qreal                y,
                               qreal                width,
                               qreal                height,
                               const QVariant     & itemFocus    = QVariant(),
                               bool                 isolate      = false,
                               const QColor       & background   = Qt::transparent,
                               bool                 asynchronous = true);

    Q_INVOKABLE bool saveImage(const QString & fileName,
                               const QImage  & image, bool asynchronous = true);

    Q_INVOKABLE bool saveShot(const QString & name,
                              WWindow       * window, bool asynchronous = true);
#ifdef QT_4
    Q_INVOKABLE bool saveItemShot(const QString   & name,
                                  QGraphicsObject * item, bool asynchronous = true);
#else
    Q_INVOKABLE bool saveItemShot(const QString & name,
                                  QQuickItem    * item, bool asynchronous = true);
#endif

    Q_INVOKABLE bool saveFrame(const QString      & name,
                               WDeclarativePlayer * player, bool asynchronous = true);

    Q_INVOKABLE bool copyImage(const QString & fileName,
                               const QString & newName, bool asynchronous = true);

    Q_INVOKABLE void updateBackends() const;
    Q_INVOKABLE void resetBackends () const;

    Q_INVOKABLE void clearComponentCache() const;

    Q_INVOKABLE void clearScripts();

    Q_INVOKABLE void addWatcher   (const QString & fileName);
    Q_INVOKABLE void removeWatcher(const QString & fileName);

    Q_INVOKABLE void clearWatchers();

    // Recent

    Q_INVOKABLE void loadRecent();
    Q_INVOKABLE void saveRecent(const QString & fileName);

    // Storage

    Q_INVOKABLE bool createPath   (const QString & path, bool asynchronous = true);
    Q_INVOKABLE bool createStorage(const QString & name, bool asynchronous = true);

    Q_INVOKABLE QVariantMap loadJson(const QString & name,
                                     const QString & nameJson, bool asynchronous = true);

    Q_INVOKABLE bool saveJson(const QString     & name,
                              const QString     & nameJson,
                              const QVariantMap & map, bool asynchronous = true);

    Q_INVOKABLE QString getPathStorage(const QString & name) const;

    // Bin

    Q_INVOKABLE QString applyBin(const QString & path);

    Q_INVOKABLE void resetBin();

    // Script

    Q_INVOKABLE QString getName(int index) const;

    Q_INVOKABLE QString getVersion      (int index) const;
    Q_INVOKABLE QString getVersionParent(int index) const;

    Q_INVOKABLE QString getData(int index) const;

    // Library

    Q_INVOKABLE QStringList getLibraryNames() const;

    Q_INVOKABLE QString getLibraryFileName(int index) const;
    Q_INVOKABLE QString getLibraryPath    (int index) const;
    Q_INVOKABLE QString getLibraryName    (int index) const;

    Q_INVOKABLE int libraryIndexFromName(const QString & name);

public: // Static functions
    Q_INVOKABLE static QString createScript  (const QString & text, const QString & name);
    Q_INVOKABLE static QString createShortcut(const QString & text, const QString & name);

    Q_INVOKABLE static QString openScript();

    // QVariantList contains: bool ok, QString name, QString log.
    Q_INVOKABLE static QVariantList checkArchive(const QString & fileName);

    Q_INVOKABLE static QVariantList getVariantCheck(bool ok, const QString & name,
                                                             const QString & log);

    Q_INVOKABLE static QVariantList getVariantInstall(bool ok, const QString & log);

    Q_INVOKABLE static QQuickItem * pickItem(const QVariantList & items, qreal x, qreal y);

#ifndef SK_NO_TORRENT
    Q_INVOKABLE static void applyTorrentOptions(int connections,
                                                int upload, int download, int cache);
#endif

    Q_INVOKABLE static void applyBackend(WDeclarativePlayer * player);

    Q_INVOKABLE static QImage generateTagSource(const QString & source);
    Q_INVOKABLE static QImage generateTagPath  (const QString & path);

    Q_INVOKABLE static bool renameFile(const QString & oldPath, const QString & newPath);

    Q_INVOKABLE static bool writeFile(const QString & fileName, const QString & text);

    Q_INVOKABLE static QString getOpenFileName(const QString & title,
                                               const QString & filter = QString(),
                                               const QString & path   = QString());

    Q_INVOKABLE static QString getOpenFileUrl(const QString & title,
                                              const QString & filter = QString(),
                                              const QString & path   = QString());

    Q_INVOKABLE static QString getSaveFileName(const QString & title,
                                               const QString & filter = QString(),
                                               const QString & path   = QString());

    Q_INVOKABLE static QString getExistingDirectory(const QString & title,
                                                    const QString & path = QString());

    // QML

    // NOTE: This functions strips everything and keeps version, onHelp and onTemplate.
    Q_INVOKABLE static QString qmlStrip(const QString & fileName);

    Q_INVOKABLE static QString qmlHeader(const QString & qml);

private: // Functions
    void help() const;

    void applyPaths();

    bool createFolder(const QString & path) const;

    void createIndex();

    WControllerFileReply * copyBackends(const QString & path) const;

    bool loadData(DataScript * script, const QString & fileName);

    void loadFolder(QList<QFileInfo> & entries, const QString & path);

    void generateQml(QStringList & scripts, const QString & path,
                                            const QString & folder, QString & log) const;

    void renderItem(QPainter          & painter,
                    WDeclarativeImage * item,
                    const QRectF      & rect, qreal x, qreal y, qreal scale) const;

    void applyTranslators(const QStringList & fileNames);

    void clearTranslators();

    void updateDefines();

    void addReply(WControllerFileReply * reply, const QString & origin, const QString & target);

    QString getPathRun   (const QString & name) const;
    QString getPathBash  (const QString & name) const;
    QString getPathLocale(const QString & name) const;

    QString getFileNameTemp(const QString & fileName) const;

private: // Static functions
    static bool replaceFile(const QString & origin, const QString & target);

    // QML

    static void registerTypes();

    static QString qmlExtractFunction(const QString & qml, const QString & match);

private slots:
    void onLoaded     ();
    void onIndexLoaded();

    void onReload();

    void onBashFinished(const WBashManagerResult & result);

    void onComplete(bool ok);

    void onRecent(const QStringList & recents);

    void onFilesModified(const QString & path, const QStringList & fileNames);

    void onLocaleChanged();

signals:
    void libraryLoaded();

    void jsonLoaded(const QString & fileName, const QVariantMap & map);

    void refresh(const QStringList & fileNames);

    void bashFinished(const QVariantMap & map);

    void imageSaved(bool ok, const QString & fileName);

    void recentsChanged();

    void sourceChanged();

    void scriptsChanged();

#if defined(SK_DESKTOP) && defined(SK_CONSOLE) == false
    void associateSkyChanged();
#endif

public: // Properties
#ifdef SK_DESKTOP
    QString argument() const;

    QStringList arguments() const;
#endif

    static int code();
    void       setCode(int code);

    QString source() const;
    void    setSource(const QString & source);

    QString path     () const;
    QString pathBin  () const;
    QString pathShots() const;

    int count() const;

    QString name() const;

    int libraryCount() const;

    QStringList recents() const;

#if defined(SK_DESKTOP) && defined(SK_CONSOLE) == false
    bool associateSky   () const;
    void setAssociateSky(bool associate);
#endif

private: // Variables
    QString _argument;

    QStringList _arguments;

    QString _urlIndex;

    static int _code;

    QString _source;

    DataLocal    _local;
    DataOnline * _online;
    DataScript * _script;

    WCache * _cache;

    QString _path;
    QString _pathData;
    QString _pathBin;
    QString _pathSkz;

    QStringList _defines;

    WBackendIndex * _index;

    WBashScript * _bash;

    WBashManager * _manager;

    QList<ControllerCoreItem> _library;

    QHash<WControllerFileReply *, ControllerCoreFile> _replies;

    QStringList _recents;

    WFileWatcher _watcher;

    QTranslator * _translator;

    QList<QTranslator *> _translators;

private:
    Q_DISABLE_COPY      (ControllerCore)
    W_DECLARE_CONTROLLER(ControllerCore)
};

#endif // CONTROLLERCORE_H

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

#include "ControllerCore.h"

// Qt includes
#include <QPainter>
#include <QTranslator>
#ifdef QT_4
#include <QCoreApplication>
#include <QDeclarativeEngine>
#else
#include <QQmlEngine>
#include <QJsonObject>
#endif
//#include <QNetworkDiskCache>
#ifdef SK_DESKTOP
#include <QFileDialog>
#else
#include <QDir>
#if defined(Q_OS_ANDROID) && defined(QT_5) && QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
    #include <QtAndroid>
#endif
#endif
#ifndef QT_OLD
#include <QCollator>
#endif


// Sk includes
#include <WControllerApplication>
#include <WControllerDeclarative>
#include <WControllerView>
#include <WControllerFile>
#include <WControllerNetwork>
#include <WControllerDownload>
#include <WControllerPlaylist>
#include <WControllerMedia>
#include <WControllerTorrent>
#include <WView>
#include <WViewResizer>
#include <WViewDrag>
#include <WWindow>
#include <WCache>
#include <WUnzipper>
#include <WActionCue>
#include <WInputCue>
#include <WLoaderNetwork>
#include <WLoaderVbml>
#include <WLoaderBarcode>
#include <WLoaderWeb>
#include <WLoaderTorrent>
#include <WLoaderSuggest>
#include <WLoaderRecent>
#include <WLoaderTracks>
#include <WHookOutputBarcode>
#include <WHookTorrent>
#include <WLibraryFolderRelated>
#include <WAbstractTabs>
#include <WAbstractTab>
#include <WTabsTrack>
#include <WTabTrack>
#ifdef SK_VLC
#include <WVlcEngine>
#include <WBackendVlc>
#else
#include <WBackendFfmpeg>
#endif
#include <WBackendSubtitle>
#include <WBackendIndex>
#include <WBackendTorrent>
#include <WBackendUniversal>
#ifndef QT_4
#include <WFilterBarcode>
#endif
#include <WModelRange>
#include <WModelList>
#include <WModelOutput>
#include <WModelLibraryFolder>
#include <WModelPlaylist>
#include <WModelCompletionGoogle>
#include <WModelContextual>
#include <WModelTabs>
#include <WImageFilterColor>
#include <WImageFilterMask>
#include <WDeclarativeApplication>
#include <WDeclarativeMouseArea>
#include <WDeclarativeMouseWatcher>
#include <WDeclarativeListView>
#include <WDeclarativeContextualPage>
#include <WDeclarativeAnimated>
#include <WDeclarativeBorders>
#include <WDeclarativeImage>
#include <WDeclarativeImageSvg>
#include <WDeclarativeBorderImage>
#include <WDeclarativeTextSvg>
#include <WDeclarativeAmbient>
#include <WDeclarativeBarcode>
#include <WDeclarativeScanner>
#ifdef SK_DESKTOP
#include <WDeclarativeScannerHover>
#endif
#include <WBarcodeWriter>

// Application includes
#include <DataOnline>
#include <DataScript>

W_INIT_CONTROLLER(ControllerCore)

//-------------------------------------------------------------------------------------------------
// Static variables

// NOTE: Also check DataLocal_patch, version_windows.
static const QString CORE_VERSION = "3.1.3-0";

static const int CORE_CACHE        = 1048576 * 100; // 100 megabytes
static const int CORE_CACHE_PIXMAP = 1048576 *  30; //  30 megabytes

#ifdef Q_OS_MACOS
static const QString PATH_STORAGE = "../../../storage";
static const QString PATH_BIN     = "../../../bin";
static const QString PATH_RUN     = "../../../run";
static const QString PATH_BASH    = "../../../bash";
#elif defined(Q_OS_LINUX) && defined(SK_DEPLOY)
// NOTE linux: Taking the AppImage folder tree into account.
static const QString PATH_STORAGE = "../../storage";
static const QString PATH_BIN     = "../../bin";
static const QString PATH_RUN     = "../../run";
static const QString PATH_BASH    = "../../bash";
#else
static const QString PATH_STORAGE = "storage";
static const QString PATH_BIN     = "bin";
static const QString PATH_RUN     = "run";
static const QString PATH_BASH    = "bash";
#endif

#ifndef SK_DEPLOY
#ifdef Q_OS_MACOS
static const QString PATH_BACKEND = "../../../../../backend";
#else
static const QString PATH_BACKEND = "../../backend";
#endif
#endif

static const int CORE_WATCHER_INTERVAL = 200;

//=================================================================================================
// ControllerCoreReadRecent
//=================================================================================================

class ControllerCoreReadRecent : public WAbstractThreadAction
{
    Q_OBJECT

public: // Static functions
    static QStringList loadRecents(const QString & path);

protected: // WAbstractThreadAction reimplementation
    /* virtual */ WAbstractThreadReply * createReply() const;

protected: // WAbstractThreadAction implementation
    /* virtual */ bool run();

public: // Variables
    QString path;
};

class ControllerCoreReadReply : public WAbstractThreadReply
{
    Q_OBJECT

protected: // WAbstractThreadReply reimplementation
    /* virtual */ void onCompleted(bool ok);

signals:
    void loaded(const QStringList & recents);

public: // Variables
    QStringList recents;
};

/* static */ QStringList ControllerCoreReadRecent::loadRecents(const QString & path)
{
    QString content = WControllerFile::readAll(path);

    return WControllerApplication::split(content, '\n');
}

/* virtual */ WAbstractThreadReply * ControllerCoreReadRecent::createReply() const
{
    return new ControllerCoreReadReply;
}

/* virtual */ bool ControllerCoreReadRecent::run()
{
    ControllerCoreReadReply * reply = qobject_cast<ControllerCoreReadReply *> (this->reply());

    if (QFile::exists(path) == false) return false;

    reply->recents = loadRecents(path);

    return true;
}

/* virtual */ void ControllerCoreReadReply::onCompleted(bool)
{
    emit loaded(recents);
}

//=================================================================================================
// ControllerCoreWriteRecent
//=================================================================================================

class ControllerCoreWriteRecent : public WControllerFileAction
{
    Q_OBJECT

protected: // WAbstractThreadAction implementation
    /* virtual */ bool run();

public: // Variables
    QString path;

    QString fileName;
};

/* virtual */ bool ControllerCoreWriteRecent::run()
{
    QStringList recents;

    if (QFile::exists(path))
    {
        recents = ControllerCoreReadRecent::loadRecents(path);
    }

    if (recents.contains(fileName))
    {
        recents.removeOne(fileName);
    }

    recents.prepend(fileName);

    QString content;

    foreach (const QString & string, recents)
    {
        content.append(string + '\n');
    }

    WControllerFile::writeFile(path, content.toUtf8());

    return true;
}

//=================================================================================================
// ControllerCoreReadJson
//=================================================================================================

class ControllerCoreReadJson : public WAbstractThreadAction
{
    Q_OBJECT

public: // Static functions
    static QVariantMap load(const QString & fileName);

protected: // WAbstractThreadAction reimplementation
    /* virtual */ WAbstractThreadReply * createReply() const;

protected: // WAbstractThreadAction implementation
    /* virtual */ bool run();

public: // Variables
    QString fileName;
};

class ControllerCoreReplyJson : public WAbstractThreadReply
{
    Q_OBJECT

protected: // WAbstractThreadReply reimplementation
    /* virtual */ void onCompleted(bool ok);

signals:
    void loaded(const QString & fileName, const QVariantMap & map);

public: // Variables
    QString     fileName;
    QVariantMap map;
};

/* static */ QVariantMap ControllerCoreReadJson::load(const QString & fileName)
{
#ifdef QT_OLD
    return QVariantMap();
#else
    QByteArray json = WControllerFile::readAll(fileName);

    QJsonDocument document = QJsonDocument::fromJson(json);

    return document.object().toVariantMap();
#endif
}

/* virtual */ WAbstractThreadReply * ControllerCoreReadJson::createReply() const
{
    return new ControllerCoreReplyJson;
}

/* virtual */ bool ControllerCoreReadJson::run()
{
    ControllerCoreReplyJson * reply = qobject_cast<ControllerCoreReplyJson *> (this->reply());

    if (QFile::exists(fileName) == false) return false;

    reply->fileName = fileName;

    reply->map = load(fileName);

    return true;
}

/* virtual */ void ControllerCoreReplyJson::onCompleted(bool)
{
    emit loaded(fileName, map);
}

//=================================================================================================
// ControllerCoreWriteJson
//=================================================================================================

class ControllerCoreWriteJson : public WControllerFileAction
{
    Q_OBJECT

public: // Static functions
    static bool save(const QString & fileName, const QVariantMap & map);

protected: // WAbstractThreadAction implementation
    /* virtual */ bool run();

public: // Variables
    QString     fileName;
    QVariantMap map;
};

/* static */ bool ControllerCoreWriteJson::save(const QString & fileName, const QVariantMap & map)
{
#ifdef QT_OLD
    return false;
#else
    QJsonObject object = QJsonObject::fromVariantMap(map);

    QJsonDocument document(object);

    return WControllerFile::writeFile(fileName, document.toJson());
#endif
}

/* virtual */ bool ControllerCoreWriteJson::run()
{
    return save(fileName, map);
}

//=================================================================================================
// ControllerCore
//=================================================================================================

// NOTE: The code outlives the controller.
/* static */ int ControllerCore::_code = 0;

ControllerCore::ControllerCore() : WController()
{
    _online = NULL;
    _script = NULL;

    _cache = NULL;

    _index = NULL;

    _bash = NULL;

    _translator = NULL;

    //---------------------------------------------------------------------------------------------
    // Settings

    sk->setName("Sky-runtime");

    sk->setVersion(CORE_VERSION);

#ifdef Q_OS_LINUX
#ifdef SK_DEPLOY
    sk->setIcon(":/icons/icon.svg");
#else
    sk->setIcon("icons/icon.svg");
#endif
#endif

    _pathData = QDir::fromNativeSeparators(WControllerFile::pathWritable());

#ifdef SK_DEPLOY
    QString path = WControllerFile::applicationPath(PATH_STORAGE);

    // NOTE: When an application level storage folder is found we assume that we have to use it.
    //       This enables independent runtime instances to coexist on the system while having their
    //       own parameters.
    if (QFile::exists(path))
    {
        _path = path;
    }
    else _path = _pathData;
#else
    _path = WControllerFile::applicationPath(PATH_STORAGE);
#endif

    wControllerFile->setPathStorage(_path);

    wControllerView->setLoadMode(WControllerView::LoadVisible);

    //---------------------------------------------------------------------------------------------
    // DataLocal

    _local.setSaveEnabled(true);

    _local.load(true);

    //---------------------------------------------------------------------------------------------
    // QML
    //---------------------------------------------------------------------------------------------
    // Qt

    qmlRegisterUncreatableType<QAbstractItemModel>("Sky", 1,0, "QAbstractItemModel",
                                                   "QAbstractItemModel is abstract");

    //---------------------------------------------------------------------------------------------
    // Global

    qmlRegisterUncreatableType<WControllerApplication>("Sky", 1,0, "Sk", "Sk is not creatable");

    //---------------------------------------------------------------------------------------------
    // Application

    qmlRegisterType<WDeclarativeApplication>("Sky", 1,0, "Application");

    //---------------------------------------------------------------------------------------------
    // Kernel

    qmlRegisterUncreatableType<WAbstractTabs>("Sky", 1,0, "AbstractTabs",
                                              "AbstractTabs is abstract");

    qmlRegisterUncreatableType<WAbstractTab>("Sky", 1,0, "AbstractTab",
                                             "AbstractTab is abstract");

    qmlRegisterType<WActionCue>("Sky", 1,0, "ActionCue");
    qmlRegisterType<WInputCue> ("Sky", 1,0, "InputCue");

    //---------------------------------------------------------------------------------------------
    // View

    qmlRegisterUncreatableType<WView>("Sky", 1,0, "View", "View is abstract");

    qmlRegisterType<WViewResizer>("Sky", 1,0, "ViewResizer");
    qmlRegisterType<WViewDrag>   ("Sky", 1,0, "ViewDrag");

    qmlRegisterType<WWindow>("Sky", 1,0, "BaseWindow");

    //---------------------------------------------------------------------------------------------
    // Image

    qmlRegisterUncreatableType<WImageFilter>("Sky", 1,0, "ImageFilter", "ImageFilter is abstract");

    qmlRegisterType<WImageFilterColor>("Sky", 1,0, "ImageFilterColor");
    qmlRegisterType<WImageFilterMask> ("Sky", 1,0, "ImageFilterMask");

    qmlRegisterType<WDeclarativeGradient>    ("Sky", 1,0, "ScaleGradient");
    qmlRegisterType<WDeclarativeGradientStop>("Sky", 1,0, "ScaleGradientStop");

    //---------------------------------------------------------------------------------------------
    // Declarative

    qmlRegisterType<WDeclarativeMouseArea>   ("Sky", 1,0, "SkyMouseArea");
    qmlRegisterType<WDeclarativeMouseWatcher>("Sky", 1,0, "MouseWatcher");

    qmlRegisterType<WDeclarativeListHorizontal>("Sky", 1,0, "ListHorizontal");
    qmlRegisterType<WDeclarativeListVertical>  ("Sky", 1,0, "ListVertical");

    qmlRegisterType<WDeclarativeContextualPage>("Sky", 1,0, "ContextualPage");

    qmlRegisterType<WDeclarativeAnimated>("Sky", 1,0, "Animated");

    qmlRegisterType<WDeclarativeBorders>("Sky", 1,0, "Borders");

    qmlRegisterType<WDeclarativeGradient>    ("Sky", 1,0, "ScaleGradient");
    qmlRegisterType<WDeclarativeGradientStop>("Sky", 1,0, "ScaleGradientStop");

    qmlRegisterUncreatableType<WDeclarativeImageBase>("Sky", 1,0, "ImageBase",
                                                      "ImageBase is abstract");

    qmlRegisterType<WDeclarativeImage>     ("Sky", 1,0, "SkyImage");
    qmlRegisterType<WDeclarativeImageScale>("Sky", 1,0, "ImageScale");
    qmlRegisterType<WDeclarativeImageSvg>  ("Sky", 1,0, "ImageSvg");

#ifdef QT_4
    qmlRegisterType<WDeclarativeImageSvgScale>("Sky", 1,0, "ImageSvgScale");
#endif

    qmlRegisterType<WDeclarativeBorderImage>     ("Sky", 1,0, "SkyBorderImage");
    qmlRegisterType<WDeclarativeBorderImageScale>("Sky", 1,0, "BorderImageScale");
    qmlRegisterType<WDeclarativeBorderGrid>      ("Sky", 1,0, "BorderGrid");

    qmlRegisterType<WDeclarativeTextSvg>("Sky", 1,0, "TextSvg");

#ifdef QT_4
    qmlRegisterType<WDeclarativeTextSvgScale>("Sky", 1,0, "TextSvgScale");
#endif

    qmlRegisterType<WDeclarativePlayer> ("Sky", 1,0, "Player");
    qmlRegisterType<WDeclarativeAmbient>("Sky", 1,0, "Ambient");

    qmlRegisterType<WDeclarativeScanner>("Sky", 1,0, "Scanner");

#ifdef SK_DESKTOP
    qmlRegisterType<WDeclarativeScannerHover>("Sky", 1,0, "ScannerHover");
#endif

    qmlRegisterType<WDeclarativeBarcode>("Sky", 1,0, "Barcode");

    //---------------------------------------------------------------------------------------------
    // Models

    qmlRegisterType<WModelRange>("Sky", 1,0, "ModelRange");

    qmlRegisterType<WModelList>("Sky", 1,0, "ModelList");

    qmlRegisterType<WModelOutput>("Sky", 1,0, "ModelOutput");

    qmlRegisterType<WModelLibraryFolder>        ("Sky", 1,0, "ModelLibraryFolder");
    qmlRegisterType<WModelLibraryFolderFiltered>("Sky", 1,0, "ModelLibraryFolderFiltered");

    qmlRegisterType<WModelPlaylist>        ("Sky", 1,0, "ModelPlaylist");
    qmlRegisterType<WModelPlaylistFiltered>("Sky", 1,0, "ModelPlaylistFiltered");

    qmlRegisterType<WModelCompletionGoogle>("Sky", 1,0, "ModelCompletionGoogle");

    qmlRegisterType<WModelContextual>("Sky", 1,0, "ModelContextual");

    qmlRegisterType<WModelTabs>("Sky", 1,0, "ModelTabs");

    //---------------------------------------------------------------------------------------------
    // Multimedia

    qmlRegisterUncreatableType<WBackendNet>("Sky", 1,0, "BackendNet", "BackendNet is abstract");

    qmlRegisterUncreatableType<WAbstractBackend>("Sky", 1,0, "AbstractBackend",
                                                 "AbstractBackend is abstract");

    qmlRegisterUncreatableType<WAbstractHook>("Sky", 1,0, "AbstractHook",
                                              "AbstractHook is abstract");

    qmlRegisterUncreatableType<WHookOutput>("Sky", 1,0, "HookOutput",
                                            "HookOutput is not creatable");

    qmlRegisterUncreatableType<WLocalObject>("Sky", 1,0, "LocalObject", "LocalObject is abstract");

    qmlRegisterUncreatableType<WLibraryItem>("Sky", 1,0, "LibraryItem", "LibraryItem is abstract");

    qmlRegisterType<WLibraryFolder>       ("Sky", 1,0, "LibraryFolder");
    qmlRegisterType<WLibraryFolderRelated>("Sky", 1,0, "LibraryFolderRelated");

    qmlRegisterType<WPlaylist>("Sky", 1,0, "Playlist");

    qmlRegisterType<WTabsTrack>("Sky", 1,0, "BaseTabsTrack");
    qmlRegisterType<WTabTrack> ("Sky", 1,0, "TabTrack");

    qmlRegisterUncreatableType<WBackendIndex>("Sky", 1,0, "BackendIndex",
                                              "BackendIndex is not creatable");

#ifdef SK_VLC
    qmlRegisterType<WBackendVlc>     ("Sky", 1,0, "BackendVlc");
#else
    qmlRegisterType<WBackendFfmpeg>  ("Sky", 1,0, "BackendFfmpeg");
#endif
    qmlRegisterType<WBackendSubtitle>("Sky", 1,0, "BackendSubtitle");

#ifndef QT_4
    qmlRegisterType<WFilterBarcode>("Sky", 1,0, "FilterBarcode");
#endif

    //---------------------------------------------------------------------------------------------
    // Events

    qmlRegisterUncreatableType<WDeclarativeDropEvent>("Sky", 1,0, "DeclarativeDropEvent",
                                                      "DeclarativeDropEvent is not creatable");

    qmlRegisterUncreatableType<WDeclarativeKeyEvent>("Sky", 1,0, "DeclarativeKeyEvent",
                                                     "DeclarativeKeyEvent is not creatable");

    //---------------------------------------------------------------------------------------------
    // Sky-runtime

    qmlRegisterUncreatableType<ControllerCore>("Sky", 1,0, "ControllerCore",
                                               "ControllerCore is not creatable");

    qmlRegisterType<DataLocal>("Sky", 1,0, "DataLocal");

    //---------------------------------------------------------------------------------------------
    // Context

    wControllerDeclarative->setContextProperty("sk",   sk);

    wControllerDeclarative->setContextProperty("core",  this);
    wControllerDeclarative->setContextProperty("local", &_local);
}

//-------------------------------------------------------------------------------------------------
// Interface
//-------------------------------------------------------------------------------------------------

#ifdef SK_DESKTOP

/* Q_INVOKABLE */ int ControllerCore::applyArguments(int & argc, char ** argv)
{
    if (argc < 2) return -1;

    for (int i = 1; i < argc; i++)
    {
        QString string = argv[i];

        QString name = string.toLower();

        if (name == "--cli")
        {
            sk->setCli(true);
        }
        else if (name.startsWith("--index="))
        {
            _urlIndex = string.mid(8);
        }
        else if (name == "--help")
        {
            help();

            return 0;
        }
        // NOTE: The first argument that is not an option is the script, and the ones after it
        //       are its own, options included: it reads them as 'arguments'.
        else if (_argument.isEmpty() == false)
        {
            _arguments.append(string);
        }
        else if (string.startsWith("--") == false) _argument = string;
    }

    return -1;
}

#endif

/* Q_INVOKABLE */ void ControllerCore::load()
{
    if (_cache) return;

    //---------------------------------------------------------------------------------------------
    // Environment

    _pathBin = _local.bin();

    if (_pathBin.isEmpty() == false)
    {
        _pathSkz = _pathBin + "/skz";

        wControllerDeclarative->engine()->addImportPath(_pathSkz + "/src");

        qputenv("SKY_PATH_BIN", _pathBin.toUtf8());
    }
    else applyPaths();

    //---------------------------------------------------------------------------------------------
    // DataLocal

    // NOTE: We make sure the storage folder is created.
    _local.createPath();

    //---------------------------------------------------------------------------------------------
    // Message handler

    // FIXME Qt4.8.7: qInstallMsgHandler breaks QML 'Keys' events.
#ifndef QT_4
    wControllerFile->initMessageHandler();
#endif

    //---------------------------------------------------------------------------------------------
    // Paths

    qDebug("Sky-runtime %s", sk->version().C_STR);

    qDebug("Path storage: %s", _path.C_STR);
    qDebug("Path log:     %s", wControllerFile->pathLog().C_STR);
    qDebug("Path config:  %s", _local.getFilePath().C_STR);
    qDebug("Path bin:     %s", _pathBin.C_STR);

    //---------------------------------------------------------------------------------------------
    // Controllers

    W_CREATE_CONTROLLER(WControllerPlaylist);

#if defined(SK_VLC) && defined(Q_OS_WIN)
    QStringList options = WVlcEngine::getOptions();

    // NOTE VLC Windows: This is useful if we want a specific volume for each player.
    options.append("--aout=directsound");

    W_CREATE_CONTROLLER_1(WControllerMedia, options);
#else
    W_CREATE_CONTROLLER(WControllerMedia);
#endif

#ifndef SK_NO_TORRENT
    W_CREATE_CONTROLLER_2(WControllerTorrent, _path + "/torrents", _local._torrentPort);
#endif

    //---------------------------------------------------------------------------------------------
    // Log

#ifndef SK_DEPLOY
    wControllerMedia->startLog();
#endif

    //---------------------------------------------------------------------------------------------
    // Cache

    _cache = new WCache(_path + "/cache", CORE_CACHE);

    wControllerFile->setCache(_cache);

    //---------------------------------------------------------------------------------------------
    // PixmapCache

    WPixmapCache::setSizeMax(CORE_CACHE_PIXMAP);

    //---------------------------------------------------------------------------------------------
    // LoaderVbml

    wControllerPlaylist->registerLoader(WBackendNetQuery::TypeVbml, new WLoaderVbml(this));

    //---------------------------------------------------------------------------------------------
    // LoaderBarcode

    wControllerPlaylist->registerLoader(WBackendNetQuery::TypeImage, new WLoaderBarcode(this));

#ifndef SK_NO_LOADERWEB
    //---------------------------------------------------------------------------------------------
    // LoaderWeb

    wControllerPlaylist->registerLoader(WBackendNetQuery::TypeWeb, new WLoaderWeb(this));
#endif

#ifndef SK_NO_TORRENT
    //---------------------------------------------------------------------------------------------
    // LoaderTorrent

    WLoaderTorrent * loaderTorrent = new WLoaderTorrent(this);

    wControllerPlaylist->registerLoader(WBackendNetQuery::TypeTorrent, loaderTorrent);
    wControllerTorrent ->registerLoader(WBackendNetQuery::TypeTorrent, loaderTorrent);

    //---------------------------------------------------------------------------------------------
    // Torrents

    applyTorrentOptions(_local._torrentConnections,
                        _local._torrentUpload, _local._torrentDownload, _local._torrentCache);
#endif

    //---------------------------------------------------------------------------------------------
    // Backends

    QString path = _path + "/backend";

    // NOTE: The '--index' url does not use the local backends.
    if (_urlIndex.isEmpty() && QFile::exists(path) == false)
    {
        if (QDir().mkpath(path) == false)
        {
            qWarning("ControllerCore::run: Failed to create folder %s.", path.C_STR);

            return;
        }

        WControllerFileReply * reply = copyBackends(path);

        connect(reply, SIGNAL(complete(bool)), this, SLOT(onLoaded()));
    }
    else createIndex();

    //---------------------------------------------------------------------------------------------
    // Bash

    _bash = new WBashScript(this);

#ifdef Q_OS_WIN
    path = WControllerFile::applicationPath("git/usr/bin/bash.exe");

    _bash->setPathBash(path);

    // NOTE windows: Our Git bash starts about 25 processes for the login so we skip it.
    _bash->setLoginEnabled(false);
#endif

    //---------------------------------------------------------------------------------------------
    // BashManager

    _manager = new WBashManager(this);

#ifdef Q_OS_WIN
    _manager->setPathBash(path);

    _manager->setLoginEnabled(false);
#endif

    connect(_manager, SIGNAL(finished    (const WBashManagerResult &)),
            this,     SLOT(onBashFinished(const WBashManagerResult &)));

    //---------------------------------------------------------------------------------------------
    // DataOnline

    _online = new DataOnline(this);

    //---------------------------------------------------------------------------------------------
    // Watcher

    wControllerFile->setWatcherInterval(CORE_WATCHER_INTERVAL);

    //---------------------------------------------------------------------------------------------
    // QML

    qmlRegisterType<DataOnline>("Sky", 1,0, "DataOnline");
    qmlRegisterType<DataScript>("Sky", 1,0, "DataScript");

    wControllerDeclarative->setContextProperty("controllerFile",     wControllerFile);
    wControllerDeclarative->setContextProperty("controllerNetwork",  wControllerNetwork);
    wControllerDeclarative->setContextProperty("controllerView",     wControllerView);
    wControllerDeclarative->setContextProperty("controllerPlaylist", wControllerPlaylist);
    wControllerDeclarative->setContextProperty("controllerMedia",    wControllerMedia);

    wControllerDeclarative->setContextProperty("online", _online);

    //---------------------------------------------------------------------------------------------
    // Translation

    QString locale = _local.locale();

    if (locale.isEmpty())
    {
        sk->setLocale(QLocale::system().name());
    }
    else sk->setLocale(locale);

    _translator = new QTranslator(this);

    path = getPathLocale(sk->locale());

    if (QFile::exists(path) && _translator->load(path))
    {
        qApp->installTranslator(_translator);
    }

    //---------------------------------------------------------------------------------------------
    // Signals

    connect(sk, SIGNAL(localeChanged()), this, SLOT(onLocaleChanged()));

    connect(&_watcher, SIGNAL(filesModified(const QString &, const QStringList &)),
            this,      SLOT(onFilesModified(const QString &, const QStringList &)));


    //---------------------------------------------------------------------------------------------
    // Save

    _local.save();
}

/* Q_INVOKABLE */ DataScript * ControllerCore::loadScript(const QString & fileName)
{
    if (fileName.isEmpty()) return NULL;

    DataScript * script = new DataScript(this);

    updateDefines();

    loadData(script, fileName);

    return script;
}

/* Q_INVOKABLE */ void ControllerCore::loadLibrary()
{
    _library.clear();

    //---------------------------------------------------------------------------------------------
    // NOTE: We want an empty 'sky' item at the top.

    ControllerCoreItem item;

    item.name = "sky";

    _library.append(item);

    //---------------------------------------------------------------------------------------------

    QList<QFileInfo> entries;

#ifdef Q_OS_ANDROID
    loadFolder(entries, "assets:/" + PATH_RUN);
#else
    loadFolder(entries, WControllerFile::applicationPath(PATH_RUN));
#endif

    loadFolder(entries, _pathSkz + "/run");

#ifndef QT_OLD
    // NOTE: We want test.sky to be listed before test-extra.sky.

    QCollator collator;

    collator.setNumericMode(true);

    std::sort(entries.begin(), entries.end(), [&](const QFileInfo & a, const QFileInfo & b)
    {
        return collator.compare(a.fileName(), b.fileName()) < 0;
    });
#endif

    QStringList names;

    foreach (const QFileInfo & info, entries)
    {
        QString name = WControllerFile::fileBaseName(info.fileName().toLower());

        if (names.contains(name)) continue;

        ControllerCoreItem item;

        item.fileName = info.absoluteFilePath();

        item.name = name;

        _library.append(item);
    }

    emit libraryLoaded();
}

/* Q_INVOKABLE */ void ControllerCore::reloadScript(int index)
{
    if (_script == NULL) return;

    updateDefines();

    _script->reload(index, _defines);
}

/* Q_INVOKABLE */ QVariantList ControllerCore::installArchive(const QString & fileName,
                                                              const QString & name)
{
    QString log;

    QString filePath = WControllerFile::filePath(fileName);

    if (QFile::exists(filePath) == false)
    {
        log.append(QString(tr("The script file does not exist %1\n")).arg(filePath));

        return getVariantInstall(false, log);
    }

    log.append(tr("\n"
                  "Install in progress...\n"));

    QList<QFileInfo> entries;

    loadFolder(entries, _pathSkz + "/run");

    QString match = name + '-';

    foreach (const QFileInfo & info, entries)
    {
        QString baseName = WControllerFile::fileBaseName(info.fileName().toLower());

        if (baseName != name && baseName.startsWith(match) == false) continue;

        log.append(QString(tr("rm %1.sky\n")).arg(baseName));

        WControllerFile::deleteFile(info.absoluteFilePath());
    }

    QString path = _pathSkz + "/src/" + name + '/';

    if (QFile::exists(path))
    {
        log.append(QString(tr("rm -rf run/%1\n")).arg(path));

        WControllerFile::deleteFolder(path);
    }

    path = _pathSkz + "/bash/" + name + '/';

    if (QFile::exists(path))
    {
        log.append(QString(tr("rm -rf run/%1\n")).arg(path));

        WControllerFile::deleteFolder(path);
    }

    QStringList list = WUnzipper::getFileNames(filePath);

    QStringList run;
    QStringList src;

    foreach (const QString & string, list)
    {
        if (string.startsWith("run/") && string.endsWith("sky", Qt::CaseInsensitive))
        {
            run.append(string);
        }
        else if (string.startsWith("src/") && string.endsWith("qml", Qt::CaseInsensitive))
        {
            src.append(string);
        }

        log.append(QString(tr("cp %1\n")).arg(string));
    }

    WUnzipper::extract(filePath, _pathSkz);

    path = _pathSkz + '/';

    updateDefines();

    generateQml(run, path, "run", log);
    generateQml(src, path, "src", log);

    // NOTE: Apply executable permissions on bash scripts.
    WControllerFile::setPermissionFiles(path + "bash",
                                        QStringList() << "*.sh",
                                        WControllerFile::ExeOwner |
                                        WControllerFile::ExeGroup |
                                        WControllerFile::ExeOther);

    log.append(tr("---\n"
                  "Install complete"));

    return getVariantInstall(true, log);
}

/* Q_INVOKABLE */ QVariantMap ControllerCore::bash(const QString     & fileName,
                                                   const QStringList & arguments)
{
    if (_bash == NULL) return WBashScript::resultToMap(WBashScriptResult());

    qDebug("BASH %s", fileName.C_STR);

    return WBashScript::resultToMap(_bash->run(fileName, arguments, false));
}

/* Q_INVOKABLE */ QVariantMap ControllerCore::bashAsync(const QString     & fileName,
                                                        const QStringList & arguments)
{
    qDebug("ASYNC %s", fileName.C_STR);

    if (_manager)
    {
        return WBashManager::resultToMap(_manager->run(fileName, arguments));
    }
    else return WBashManager::resultToMap(WBashManagerResult());
}

/* Q_INVOKABLE */ bool ControllerCore::bashSkip()
{
    if (_bash == NULL) return false;

    _bash->stop();

    return true;
}

/* Q_INVOKABLE */ bool ControllerCore::bashStop(int id)
{
    if (_manager == NULL) return false;

    if (id == -1)
    {
        _manager->clear();
    }
    else _manager->stop(id);

    return true;
}

/* Q_INVOKABLE */ void ControllerCore::bashClear()
{
    bashSkip();
    bashStop(-1);
}

/* Q_INVOKABLE */ QString ControllerCore::resolveScript(const QString & source) const
{
    QString name = source;

    if (WControllerNetwork::extractUrlExtension(name) != "sky") name += ".sky";

    QString fileName = getPathRun(name);

    if (QFile::exists(fileName)) return fileName;

    fileName = _pathSkz + "/run/" + name;

    if (QFile::exists(fileName)) return fileName;

    return source;
}

/* Q_INVOKABLE */ QString ControllerCore::resolveBash(const QString & source) const
{
    QString name = source;

    if (WControllerNetwork::extractUrlExtension(name) != "sh") name += ".sh";

    QString fileName = getPathBash(name);

    if (QFile::exists(fileName)) return fileName;

    fileName = _pathSkz + "/bash/" + name;

    if (QFile::exists(fileName)) return fileName;

    return source;
}

/* Q_INVOKABLE */ bool ControllerCore::render(const QString      & fileName,
                                              const QVariantList & items,
                                              qreal                x,
                                              qreal                y,
                                              qreal                width,
                                              qreal                height,
                                              qreal                scale,
                                              qreal                upscale,
                                              const QColor       & background,
                                              bool                 asynchronous)
{
    qreal gapX = (width  - width  * scale) / 2.0;
    qreal gapY = (height - height * scale) / 2.0;

    x = x * scale + gapX;
    y = y * scale + gapY;

    QSizeF size(width, height);

    size.scale(width * upscale, height, Qt::KeepAspectRatioByExpanding);

    QImage result(size.toSize(), QImage::Format_ARGB32);

    result.fill(background);

    QPainter painter(&result);

    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setRenderHint(QPainter::Antialiasing);

    foreach (const QVariant & variant, items)
    {
        WDeclarativeImage * item = variant.value<WDeclarativeImage *>();

        if (item == NULL) continue;

        QImage image(item->source());

        painter.save();

        painter.setOpacity(item->opacity());

        qreal sizeX = item->width () * scale * upscale;
        qreal sizeY = item->height() * scale * upscale;

        Qt::AspectRatioMode ratio = WDeclarativeImage::ratioFromFill(item->fillMode());

        QSizeF target = QSizeF(image.size()).scaled(sizeX, sizeY, ratio);

        // NOTE: A layer at its size or larger is scaled to whole pixels, and the painter draws it
        //       on whole pixels too, except a rotated one, which it places exactly. A reduction is
        //       drawn on the exact rectangle it covers, since whole pixels would move it by up to
        //       half a pixel of the output. A source over twice the target is scaled to twice it
        //       first, so that draw stays sharp.
        if (target.width() >= image.width())
        {
            image = image.scaled(qRound(sizeX),
                                 qRound(sizeY), ratio, Qt::SmoothTransformation);

            target = image.size();
        }
        else if (target.width() * 2 < image.width())
        {
            image = image.scaled((target * 2).toSize(), Qt::IgnoreAspectRatio,
                                 Qt::SmoothTransformation);
        }

        qreal positionX = (x + item->x() * scale) * upscale + (sizeX - target.width ()) / 2;
        qreal positionY = (y + item->y() * scale) * upscale + (sizeY - target.height()) / 2;

#ifdef QT_OLD
        painter.drawImage(QRectF(QPointF(positionX, positionY), target), image);
#else
        qreal rotation = item->rotation();

        if (rotation)
        {
            painter.translate(positionX, positionY);

#ifdef QT_5
            int rotateX = qRound(sizeX * 0.5);
            int rotateY = qRound(sizeY * 0.5);
#else
            QPointF origin = item->transformOriginPoint();

            int rotateX = qRound(origin.x() * scale * upscale);
            int rotateY = qRound(origin.y() * scale * upscale);
#endif

            painter.translate(rotateX, rotateY);

            painter.rotate(rotation);

            painter.translate(-rotateX, -rotateY);

            painter.drawImage(QRectF(QPointF(0, 0), target), image);
        }
        else painter.drawImage(QRectF(QPointF(positionX, positionY), target), image);

        painter.restore();
#endif
    }

    return saveImage(fileName, result, asynchronous);
}

/* Q_INVOKABLE */ bool ControllerCore::renderBox(const QString      & fileName,
                                                 const QVariantList & items,
                                                 qreal                x,
                                                 qreal                y,
                                                 qreal                width,
                                                 qreal                height,
                                                 const QVariant     & itemFocus,
                                                 bool                 isolate,
                                                 const QColor       & background,
                                                 bool                 asynchronous)
{
    qreal scale;

    if (itemFocus.isValid())
    {
        WDeclarativeImage * item = itemFocus.value<WDeclarativeImage *>();

        if (item)
        {
            scale = item->pixmapWidth() / item->width();

            if (isolate)
            {
                x *= scale;
                y *= scale;

                width  *= scale;
                height *= scale;

                QImage result(qRound(width), qRound(height), QImage::Format_ARGB32);

                result.fill(background);

                QPainter painter(&result);

                painter.setRenderHint(QPainter::SmoothPixmapTransform);
                painter.setRenderHint(QPainter::Antialiasing);

                QRectF rect(x, y, width, height);

                renderItem(painter, item, rect, x, y, scale);

                return saveImage(fileName, result, asynchronous);
            }
        }
        else scale = 1.0;
    }
    else scale = 1.0;

    x *= scale;
    y *= scale;

    width  *= scale;
    height *= scale;

    QImage result(qRound(width), qRound(height), QImage::Format_ARGB32);

    result.fill(background);

    QPainter painter(&result);

    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setRenderHint(QPainter::Antialiasing);

    QRectF rect(x, y, width, height);

    foreach (const QVariant & variant, items)
    {
        WDeclarativeImage * item = variant.value<WDeclarativeImage *>();

        if (item == NULL) continue;

        renderItem(painter, item, rect, x, y, scale);
    }

    return saveImage(fileName, result, asynchronous);
}

/* Q_INVOKABLE */ bool ControllerCore::saveImage(const QString & fileName,
                                                 const QImage  & image, bool asynchronous)
{
    QString path = getFileNameTemp(fileName);

    if (path.isEmpty()) return false;

    if (asynchronous)
    {
        if (_replies.count() > 10)
        {
            qWarning("ControllerCore::saveImage: Too many asynchronous requests");

            return false;
        }

        addReply(wControllerView->startWriteImage(path, image), path, fileName);

        return true;
    }
    else if (image.save(path, "png"))
    {
        return replaceFile(path, fileName);
    }
    else return false;
}

/* Q_INVOKABLE */ bool ControllerCore::saveShot(const QString & name,
                                                WWindow       * window, bool asynchronous)
{
    return saveImage(name, window->takeShot(), asynchronous);
}

#ifdef QT_4
/* Q_INVOKABLE static */ bool ControllerCore::saveItemShot(const QString   & name,
                                                           QGraphicsObject * item,
                                                           bool              asynchronous)
#else
/* Q_INVOKABLE static */ bool ControllerCore::saveItemShot(const QString & name,
                                                           QQuickItem    * item,
                                                           bool            asynchronous)
#endif
{
    return saveImage(name, WView::takeItemShot(item).toImage(), asynchronous);
}

/* Q_INVOKABLE */ bool ControllerCore::saveFrame(const QString      & name,
                                                 WDeclarativePlayer * player, bool asynchronous)
{
    if (player == NULL) return false;

    return saveImage(name, player->getFrame(), asynchronous);
}

/* Q_INVOKABLE */ bool ControllerCore::copyImage(const QString & fileName,
                                                 const QString & newName, bool asynchronous)
{
    QString path = getFileNameTemp(newName);

    if (path.isEmpty()) return false;

    if (asynchronous)
    {
        addReply(wControllerFile->startCopyFile(fileName, path), path, newName);

        return true;
    }
    else if (WControllerFile::copyFile(fileName, path))
    {
        return replaceFile(path, newName);
    }
    else return false;
}

//-------------------------------------------------------------------------------------------------

/* Q_INVOKABLE */ void ControllerCore::updateBackends() const
{
    if (_index == NULL || _urlIndex.isEmpty() == false) return;

    _index->update();
}

/* Q_INVOKABLE */ void ControllerCore::resetBackends() const
{
    WControllerFileReply * reply = copyBackends(_path + "/backend");

    connect(reply, SIGNAL(complete(bool)), this, SLOT(onReload()));
}

//-------------------------------------------------------------------------------------------------

/* Q_INVOKABLE */ void ControllerCore::clearComponentCache() const
{
    wControllerDeclarative->engine()->clearComponentCache();
}

//-------------------------------------------------------------------------------------------------

/* Q_INVOKABLE */ void ControllerCore::clearScripts()
{
    if (_script) _script->clear();
}

/* Q_INVOKABLE */ void ControllerCore::addWatcher(const QString & fileName)
{
    _watcher.addFile(fileName);
}

/* Q_INVOKABLE */ void ControllerCore::removeWatcher(const QString & fileName)
{
    _watcher.removePath(fileName);
}

/* Q_INVOKABLE */ void ControllerCore::clearWatchers()
{
    _watcher.clearFiles();

    if (_source.isEmpty() == false)
    {
        _watcher.addFile(_source);
    }
}

//-------------------------------------------------------------------------------------------------
// Recent

/* Q_INVOKABLE */ void ControllerCore::loadRecent()
{
    ControllerCoreReadRecent * action = new ControllerCoreReadRecent;

    action->path = _path + "/recent.txt";

    ControllerCoreReadReply * reply = qobject_cast<ControllerCoreReadReply *>
                                      (wControllerFile->startReadAction(action));

    connect(reply, SIGNAL(loaded(const QStringList &)),
            this,  SLOT(onRecent(const QStringList &)));
}

/* Q_INVOKABLE */ void ControllerCore::saveRecent(const QString & fileName)
{
    ControllerCoreWriteRecent * action = new ControllerCoreWriteRecent;

    action->path = _path + "/recent.txt";

    action->fileName = fileName;

    wControllerFile->startWriteAction(action);
}

//-------------------------------------------------------------------------------------------------
// Storage

/* Q_INVOKABLE */ bool ControllerCore::createPath(const QString & path, bool asynchronous)
{
    if (asynchronous)
    {
        wControllerFile->startCreatePath(path);

        return true;
    }
    else return WControllerFile::createPath(path);
}

/* Q_INVOKABLE */ bool ControllerCore::createStorage(const QString & name, bool asynchronous)
{
    return createPath(getPathStorage(name), asynchronous);
}

/* Q_INVOKABLE */ QVariantMap ControllerCore::loadJson(const QString & name,
                                                       const QString & nameJson, bool asynchronous)
{
    QString fileName = getPathStorage(name) + '/' + nameJson;

    if (asynchronous == false)
    {
        return ControllerCoreReadJson::load(fileName);
    }

    ControllerCoreReadJson * action = new ControllerCoreReadJson;

    action->fileName = fileName;

    ControllerCoreReplyJson * reply = qobject_cast<ControllerCoreReplyJson *>
                                      (wControllerFile->startReadAction(action));

    connect(reply, SIGNAL(loaded    (const QString &, const QVariantMap &)),
            this,  SIGNAL(jsonLoaded(const QString &, const QVariantMap &)));

    return QVariantMap();
}

/* Q_INVOKABLE */ bool ControllerCore::saveJson(const QString     & name,
                                                const QString     & nameJson,
                                                const QVariantMap & map, bool asynchronous)
{
    QString fileName = getPathStorage(name) + '/' + nameJson;

    if (asynchronous == false)
    {
        return ControllerCoreWriteJson::save(fileName, map);
    }

    ControllerCoreWriteJson * action = new ControllerCoreWriteJson;

    action->fileName = fileName;
    action->map      = map;

    return wControllerFile->startWriteAction(action);
}

/* Q_INVOKABLE */ QString ControllerCore::getPathStorage(const QString & name) const
{
    return _pathSkz + "/storage/" + name;
}

//-------------------------------------------------------------------------------------------------
// Script

/* Q_INVOKABLE */ QString ControllerCore::getName(int index) const
{
    if (_script)
    {
        return _script->getName(index);
    }
    else return QString();
}

/* Q_INVOKABLE */ QString ControllerCore::getVersion(int index) const
{
    if (_script)
    {
        return _script->getVersion(index);
    }
    else return QString();
}

/* Q_INVOKABLE */ QString ControllerCore::getVersionParent(int index) const
{
    if (_script)
    {
        return _script->getVersionParent(index);
    }
    else return QString();
}

/* Q_INVOKABLE */ QString ControllerCore::getData(int index) const
{
    if (_script)
    {
        return _script->getData(index);
    }
    else return QString();
}

//-------------------------------------------------------------------------------------------------
// Bin

/* Q_INVOKABLE */ QString ControllerCore::applyBin(const QString & path)
{
    if (_pathBin == path) return _pathBin;

    if (path.isEmpty())
    {
        resetBin();

        return _pathBin;
    }

    if (QFile::exists(path) == false) return _pathBin;

    _pathBin = QDir::fromNativeSeparators(path);

    _pathSkz = _pathBin + "/skz";

    wControllerDeclarative->engine()->addImportPath(_pathSkz + "/src");

    qputenv("SKY_PATH_BIN", _pathBin.toUtf8());

    _local.setBin(_pathBin);

    _local.save();

    return _pathBin;
}

/* Q_INVOKABLE */ void ControllerCore::resetBin()
{
    applyPaths();

    _local.setBin("");

    _local.save();
}

//-------------------------------------------------------------------------------------------------
// Library

/* Q_INVOKABLE */ QStringList ControllerCore::getLibraryNames() const
{
    QStringList list;

    foreach (const ControllerCoreItem & item, _library)
    {
        list.append(item.name);
    }

    return list;
}

/* Q_INVOKABLE */ QString ControllerCore::getLibraryFileName(int index) const
{
    if (index < 0 || index >= _library.count()) return QString();

    return _library.at(index).fileName;
}

/* Q_INVOKABLE */ QString ControllerCore::getLibraryPath(int index) const
{
    if (index < 0 || index >= _library.count()) return QString();

    return WControllerFile::folderPath(_library.at(index).fileName);
}

/* Q_INVOKABLE */ QString ControllerCore::getLibraryName(int index) const
{
    if (index < 0 || index >= _library.count()) return QString();

    return _library.at(index).name;
}

/* Q_INVOKABLE */ int ControllerCore::libraryIndexFromName(const QString & name)
{
    for (int i = 0; i < _library.count(); i++)
    {
        if (_library.at(i).name == name) return i;
    }

    return -1;
}

//-------------------------------------------------------------------------------------------------
// Static functions
//-------------------------------------------------------------------------------------------------

/* Q_INVOKABLE static */ QString ControllerCore::createScript(const QString & text,
                                                              const QString & name)
{
#ifdef SK_DESKTOP
    if (text.isEmpty()) return QString();

    QString result = QFileDialog::getSaveFileName(NULL, tr("Create .sky"),
                                                  WControllerFile::pathDocuments() + '/' + name,
                                                  tr("Sky script (*.sky)"));

    if (result.isEmpty() || WControllerFile::writeFile(result, text.toUtf8()) == false)
    {
        return QString();
    }

    return result;
#else
    Q_UNUSED(text); Q_UNUSED(name);

    return QString();
#endif
}

/* Q_INVOKABLE static */ QString ControllerCore::createShortcut(const QString & text,
                                                                const QString & name)
{
#ifdef SK_DESKTOP
    if (text.isEmpty()) return QString();

    QString result = QFileDialog::getSaveFileName(NULL, tr("Create shortcut"),
                                                  WControllerFile::pathDesktop() + '/' + name,
                                                  tr("Sky script (*.sky)"));

    if (result.isEmpty() || WControllerFile::writeFile(result, text.toUtf8()) == false)
    {
        return QString();
    }

    return result;
#else
    Q_UNUSED(text); Q_UNUSED(name);

    return QString();
#endif
}

/* Q_INVOKABLE static */ QString ControllerCore::openScript()
{
#ifdef SK_DESKTOP
    return QFileDialog::getOpenFileName(NULL, tr("Open .sky"),
                                        WControllerFile::pathDocuments(),
                                        tr("Sky (*.sky *.skz)"));
#else
    return QString();
#endif
}

/* Q_INVOKABLE static */ QVariantList ControllerCore::checkArchive(const QString & fileName)
{
    QString log;

    QStringList list = WUnzipper::getFileNames(WControllerFile::filePath(fileName));

    QString startRun    = "run/";
    QString startSrc    = "src/";
    QString startBash   = "bash/";
    QString startLocale = "locale/";
    QString startDoc    = "doc/";

    list.removeOne(startRun);
    list.removeOne(startSrc);
    list.removeOne(startBash);
    list.removeOne(startLocale);
    list.removeOne(startDoc);

    QStringList scripts;

    int index = 0;

    while (index < list.count())
    {
        QString string = list.at(index);

        if (string.startsWith(startRun))
        {
            scripts.append(list.takeAt(index));
        }
        else index++;
    }

    if (scripts.isEmpty())
    {
        log.append(tr("The run folder is absent from the archive.\n"));

        return getVariantCheck(false, "", log);
    }

    QString name = scripts.first();

    if (name.contains('-'))
    {
         name = Sk::sliceIn(name, "/", "-");
    }
    else name = Sk::sliceIn(name, "/", ".");

#ifdef QT_4
    if (name != name.toLower())
#else
    if (name.isLower() == false)
#endif
    {
        log.append(tr("The script name is not lower case.\n"));

        return getVariantCheck(false, "", log);
    }

    log.append(QString(tr("Script name: %1\n")).arg(name));

    foreach (const QString & string, scripts)
    {
        log.append(string + '\n');
    }

    QString path = name + '/';

    startBash   += path;
    startLocale += path;
    startDoc    += path;

    foreach (const QString & string, list)
    {
        if (string.startsWith(startSrc)
            ||
            string.startsWith(startBash)
            ||
            string.startsWith(startLocale)
            ||
            string.startsWith(startDoc))
        {
            log.append(string + '\n');

            continue;
        }

        log.append(QString(tr("Invalid file: %1\n")).arg(string));

        return getVariantCheck(false, "", log);
    }

    log.append(tr("---\n"
                  "Valid folder structure\n"));

    return getVariantCheck(true, name, log);
}

/* Q_INVOKABLE static */ QVariantList ControllerCore::getVariantCheck(bool            ok,
                                                                      const QString & name,
                                                                      const QString & log)
{
    QVariantList variants;

    variants.append(ok);
    variants.append(name);
    variants.append(log);

    return variants;
}

/* Q_INVOKABLE static */ QVariantList ControllerCore::getVariantInstall(bool            ok,
                                                                        const QString & log)
{
    QVariantList variants;

    variants.append(ok);
    variants.append(log);

    return variants;
}

/* Q_INVOKABLE static */ QQuickItem * ControllerCore::pickItem(const QVariantList & items,
                                                               qreal                x,
                                                               qreal                y)
{
    for (int i = items.count() - 1; i >= 0; i--)
    {
        QVariant variant = items.at(i);

        QQuickItem * item = variant.value<QQuickItem *>();

        if (item == NULL) continue;

        int width  = item->width ();
        int height = item->height();

        int positionX = item->x();
        int positionY = item->y();

        if (QRect(positionX, positionY, width, height).contains(x, y) == false) continue;

        WDeclarativeImage * itemImage = variant.value<WDeclarativeImage *>();

        if (itemImage == NULL) return item;

        QImage image(itemImage->source());

        Qt::AspectRatioMode ratio = WDeclarativeImage::ratioFromFill(itemImage->fillMode());

        image = image.scaled(width, height, ratio, Qt::FastTransformation);

        positionX = x - positionX - (width  - image.width ()) / 2;
        positionY = y - positionY - (height - image.height()) / 2;

        if (image.rect().contains(positionX, positionY) == false
            ||
            // NOTE: When we pick a transparent pixel we skip the item.
            qAlpha(image.pixel(positionX, positionY)) == 0) continue;

        return item;
    }

    return NULL;
}

#ifndef SK_NO_TORRENT

/* Q_INVOKABLE static */ void ControllerCore::applyTorrentOptions(int connections,
                                                                  int upload, int download,
                                                                  int cache)
{
    wControllerTorrent->setOptions(connections, upload * 1024, download * 1024);

    wControllerTorrent->setSizeMax(qint64(cache) * 1048576);
}

#endif

/* Q_INVOKABLE static */ void ControllerCore::applyBackend(WDeclarativePlayer * player)
{
    Q_ASSERT(player);

#ifdef SK_NO_TORRENT
    WBackendManager * backend = new WBackendManager;
#else
    WBackendTorrent * backend = new WBackendTorrent;
#endif

    player->setBackend(backend);
}

/* Q_INVOKABLE static */ QImage ControllerCore::generateTagSource(const QString & source)
{
    // NOTE: We don't want margins surrounding our QR code.
    return WBarcodeWriter::write(source, WBarcodeWriter::Text, QString(), 0).image;
}

/* Q_INVOKABLE static */ QImage ControllerCore::generateTagPath(const QString & path)
{
    return generateTagSource("https://omega.gg/" + path);
}

/* Q_INVOKABLE static */ bool ControllerCore::renameFile(const QString & oldPath,
                                                         const QString & newPath)
{
    return WControllerFile::renameFile(oldPath, newPath);
}

/* Q_INVOKABLE static */ bool ControllerCore::writeFile(const QString & fileName,
                                                        const QString & text)
{
    return WControllerFile::writeFile(fileName, text.toUtf8());
}

/* Q_INVOKABLE static */ QString ControllerCore::getOpenFileName(const QString & title,
                                                                 const QString & filter,
                                                                 const QString & path)
{
#ifdef SK_DESKTOP
    QString output = QFileDialog::getOpenFileName(NULL, title, path, filter);

    if (output.isEmpty()) return QString();

    return output;
#else
    Q_UNUSED(title); Q_UNUSED(filter); Q_UNUSED(path);

    return QString();
#endif
}

/* Q_INVOKABLE static */ QString ControllerCore::getOpenFileUrl(const QString & title,
                                                                const QString & filter,
                                                                const QString & path)
{
#ifdef SK_DESKTOP
    QString output = QFileDialog::getOpenFileName(NULL, title, path, filter);

    if (output.isEmpty()) return QString();

    return WControllerFile::fileUrl(output);
#else
    Q_UNUSED(title); Q_UNUSED(filter); Q_UNUSED(path);

    return QString();
#endif
}

/* Q_INVOKABLE static */ QString ControllerCore::getSaveFileName(const QString & title,
                                                                 const QString & filter,
                                                                 const QString & path)
{
#ifdef SK_DESKTOP
    QString output = QFileDialog::getSaveFileName(NULL, title, path, filter);

    if (output.isEmpty()) return QString();

    return output;
#else
    Q_UNUSED(title); Q_UNUSED(filter); Q_UNUSED(path);

    return QString();
#endif
}

/* Q_INVOKABLE static */ QString ControllerCore::getExistingDirectory(const QString & title,
                                                                      const QString & path)
{
#ifdef SK_DESKTOP
    QString output = QFileDialog::getExistingDirectory(NULL, title, path);

    if (output.isEmpty()) return QString();

    return output;
#else
    Q_UNUSED(title); Q_UNUSED(path);

    return QString();
#endif
}

//-------------------------------------------------------------------------------------------------
// QML

// NOTE: This functions strips everything and keeps version, onHelp and onTemplate.
/* Q_INVOKABLE static */ QString ControllerCore::qmlStrip(const QString & fileName)
{
    QString qml = WControllerFile::readAll(fileName);

    if (qml.isEmpty()) return QString();

    QString version;

    int index = qml.indexOf("property string version");

    if (index != -1)
    {
        int indexA = qml.indexOf('"', index);

        if (indexA != -1)
        {
            indexA++;

            int indexB = qml.indexOf('"', indexA);

            if (indexB != -1)
            {
                version = qml.mid(indexA, indexB - indexA);
            }
        }
    }

    QString onHelp     = qmlExtractFunction(qml, "function onHelp");
    QString onTemplate = qmlExtractFunction(qml, "function onTemplate");

    QString result;

    QString header = Sk::getLine(qml);

    // NOTE: This is useful to parse the name and the version.
    if (header.startsWith("//")) result += header + '\n';

#ifdef QT_4
    result += "import QtQuick 1.0\nQtObject {";
#else
    result += "import QtQuick 2.0\nQtObject {";
#endif

    if (version.isEmpty() == false)
    {
        result += "\nproperty string version: \"" + version + '"';
    }

    if (onHelp    .isEmpty() == false) result += '\n' + onHelp;
    if (onTemplate.isEmpty() == false) result += '\n' + onTemplate;

    return result + "\n}";
}

/* Q_INVOKABLE static */ QString ControllerCore::qmlHeader(const QString & qml)
{
    QString line = Sk::getLine(qml);

    if (line.isEmpty() || line.startsWith("//") == false) return QString();

    int index = line.indexOf(':');

    if (index == -1)
    {
        return line.simplified();
    }
    else return line.left(index).simplified();
}

//-------------------------------------------------------------------------------------------------
// Functions private
//-------------------------------------------------------------------------------------------------

void ControllerCore::help() const
{
    createFolder(_path);

    // FIXME Qt4.8.7: qInstallMsgHandler breaks QML 'Keys' events.
#ifndef QT_4
    wControllerFile->initMessageHandler();
#endif

    qInfo("sky %s\n", sk->version().C_STR);

    qInfo("Usage: sky <script> [options]\n"
          "\n"
          "Where <script> is a .sky script or a .skz archive.\n"
          "\n"
          "--help           Print the help\n"
          "--cli            Run the script headless\n"
          "--index=<url>    Load the backends from this custom index\n"
          "\n"
          "The options after <script> are its own, it reads them as core.arguments.");
}

void ControllerCore::applyPaths()
{
    _pathBin = WControllerFile::applicationPath(PATH_BIN);

    _pathBin = QDir::fromNativeSeparators(_pathBin);

    _pathSkz = _pathBin + "/skz";

    wControllerDeclarative->engine()->addImportPath(_pathSkz + "/src");

    qputenv("SKY_PATH_BIN", _pathBin.toUtf8());
}

bool ControllerCore::createFolder(const QString & path) const
{
    if (QFile::exists(path) || QDir().mkpath(path)) return true;

    qWarning("ControllerCore::createFolder: Failed to create folder %s.", path.C_STR);

    return false;
}

void ControllerCore::createIndex()
{
    if (_urlIndex.isEmpty())
    {
#ifdef SK_NO_TORRENT
        _index = new WBackendIndex(WControllerFile::fileUrl(_path + "/backend/indexLite.vbml"));
#else
        _index = new WBackendIndex(WControllerFile::fileUrl(_path + "/backend/index.vbml"));
#endif
    }
    else _index = new WBackendIndex(_urlIndex);

    connect(_index, SIGNAL(loaded()), this, SLOT(onIndexLoaded()));
}

WControllerFileReply * ControllerCore::copyBackends(const QString & path) const
{
#ifdef SK_DEPLOY
#ifdef Q_OS_ANDROID
    return WControllerPlaylist::copyBackends("assets:/backend", path);
#else
    return WControllerPlaylist::copyBackends(WControllerFile::applicationPath("backend"), path);
#endif
#else
    return WControllerPlaylist::copyBackends(WControllerFile::applicationPath(PATH_BACKEND), path);
#endif
}

bool ControllerCore::loadData(DataScript * script, const QString & fileName)
{
    qDebug("LOADING %s", fileName.C_STR);

    QString data = WControllerFile::generateQml(fileName, _defines);

    QString line = Sk::getLine(data);

    //qDebug(line.C_STR);

    line = line.mid(line.indexOf('/') + 2).toLower();

    QStringList list = Sk::split(line, ':');

    if (list.isEmpty())
    {
        qWarning("ControllerCore::loadData: Failed to load %s", fileName.C_STR);

        return false;
    }

    int index;

    if (list.count() == 1) index = 0;
    else                   index = 1;

    QStringList pair = Sk::split(list.at(index).simplified(), ' ');

    if (pair.isEmpty())
    {
        qWarning("ControllerCore::loadData: Failed to load %s", fileName.C_STR);

        return false;
    }

    QString parent = pair.at(0);

    DataScriptItem item;

    item.fileName = fileName;

    QString fileLocale = fileName.left(fileName.lastIndexOf("run/"));

    QString base = WControllerFile::fileBaseName(fileName);

    base = base.left(base.lastIndexOf('-'));

    fileLocale += "locale/" + base + '/' + sk->locale() + ".qm";

    if (QFile::exists(fileLocale))
    {
        item.fileLocale = fileLocale;
    }

    if (pair.count() > 1)
    {
        item.versionParent = pair.at(1);

        QString version = list.at(0).simplified();

        if (index)
        {
            pair = Sk::split(version, ' ');

            if (pair.count() == 2)
            {
                item.version = pair.at(1);
            }
            else item.version = version;
        }
    }

    item.data = data;

    script->prepend(item);

    if (parent == "sky") return true;

    QString name = parent + ".sky";

    QString path = getPathRun(name);

    if (QFile::exists(path))
    {
        return loadData(script, path);
    }
    else return loadData(script, _pathSkz + "/run/" + name);
}

void ControllerCore::loadFolder(QList<QFileInfo> & entries, const QString & path)
{
    foreach (const QFileInfo & info, QDir(path).entryInfoList(QDir::Files))
    {
        if (info.suffix().toLower() != "sky") continue;

        entries.append(info);
    }
}

void ControllerCore::generateQml(QStringList   & scripts,
                                 const QString & path,
                                 const QString & folder, QString & log) const
{
    if (scripts.isEmpty()) return;

    QString base = path + folder + "/base";

    WControllerFile::deleteFolder(base);
    WControllerFile::createFolder(base);

    foreach (const QString & script, scripts)
    {
        QString fileName = path + script;

        QString baseName = base + '/' + WControllerFile::fileName(script);

        WControllerFile::renameFile(fileName, baseName);

        log.append(QString(tr("generate %1\n")).arg(script));

        if (WControllerFile::writeQml(baseName, fileName, _defines) == false)
        {
            qWarning("ControllerCore::generateQml: Failed to generate %s", fileName.C_STR);
        }
    }
}

void ControllerCore::renderItem(QPainter          & painter,
                                WDeclarativeImage * item,
                                const QRectF      & rect, qreal x, qreal y, qreal scale) const
{
    qreal itemX = item->x() * scale;
    qreal itemY = item->y() * scale;

    qreal sizeX = item->width () * scale;
    qreal sizeY = item->height() * scale;

    if (QRectF(itemX, itemY, sizeX, sizeY).intersects(rect) == false) return;

    painter.save();

    painter.setOpacity(item->opacity());

    QImage image(item->source());

    Qt::AspectRatioMode ratio = WDeclarativeImage::ratioFromFill(item->fillMode());

    image = image.scaled(qRound(sizeX),
                         qRound(sizeY), ratio, Qt::SmoothTransformation);

    qreal positionX = itemX - x;
    qreal positionY = itemY - y;

#ifdef QT_OLD
    painter.drawImage(QPoint(qRound(x), qRound(y)), image);
#else
    qreal rotation = item->rotation();

    if (rotation)
    {
        painter.translate(qRound(positionX), qRound(positionY));

#ifdef QT_5
        int rotateX = qRound(sizeX * 0.5);
        int rotateY = qRound(sizeY * 0.5);
#else
        QPointF origin = item->transformOriginPoint();

        int rotateX = qRound(origin.x() * scale);
        int rotateY = qRound(origin.y() * scale);
#endif

        painter.translate(rotateX, rotateY);

        painter.rotate(rotation);

        painter.translate(-rotateX, -rotateY);

        painter.drawImage(QPoint(0, 0), image);
    }
    else painter.drawImage(QPoint(positionX, positionY), image);

    painter.restore();
#endif
}

void ControllerCore::applyTranslators(const QStringList & fileNames)
{
    clearTranslators();

    foreach (const QString & fileName, fileNames)
    {
        QTranslator * translator = new QTranslator(this);

        if (translator->load(fileName))
        {
            qApp->installTranslator(translator);
        }

        _translators.append(translator);
    }
}

void ControllerCore::clearTranslators()
{
    foreach (QTranslator * translator, _translators)
    {
        qApp->removeTranslator(translator);

        delete translator;
    }

    _translators.clear();
}

void ControllerCore::updateDefines()
{
    if (_defines.isEmpty() == false) return;

    registerTypes();

#ifdef QT_4
    _defines.append("QT_4");
    _defines.append("QT_OLD");
#elif defined(QT_5)
    _defines.append("QT_5");
    _defines.append("QT_OLD");
    _defines.append("QT_NEW");
#else
    _defines.append("QT_6");
    _defines.append("QT_NEW");
#endif

#ifdef Q_OS_WIN
    _defines.append("DESKTOP");
    _defines.append("WINDOWS");
#elif defined(Q_OS_MACOS)
    _defines.append("DESKTOP");
    _defines.append("MAC");
#elif defined(Q_OS_IOS)
    _defines.append("MOBILE");
    _defines.append("IOS");
    _defines.append("NO_TORRENT");
#elif defined(Q_OS_ANDROID)
    _defines.append("MOBILE");
    _defines.append("ANDROID");
#else
    _defines.append("DESKTOP");
    _defines.append("LINUX");
#endif

#ifdef SK_DEPLOY
    _defines.append("DEPLOY");
#endif
}

void ControllerCore::addReply(WControllerFileReply * reply, const QString & origin,
                                                            const QString & target)
{
    ControllerCoreFile file;

    file.origin = origin;
    file.target = target;

    _replies.insert(reply, file);

    connect(reply, SIGNAL(complete(bool)), this, SLOT(onComplete(bool)));
}

//-------------------------------------------------------------------------------------------------

QString ControllerCore::getPathRun(const QString & name) const
{
#ifdef Q_OS_ANDROID
    return "assets:/" + PATH_RUN + '/' + name;
#else
    return WControllerFile::applicationPath(PATH_RUN + '/' + name);
#endif
}

QString ControllerCore::getPathBash(const QString & name) const
{
#ifdef Q_OS_ANDROID
    return "assets:/" + PATH_BASH + '/' + name;
#else
    return WControllerFile::applicationPath(PATH_BASH + "/" + name);
#endif
}

QString ControllerCore::getPathLocale(const QString & name) const
{
#ifdef SK_DEPLOY
    return ":/locale/" + name + ".qm";
#else
    return "locale/" + name + ".qm";
#endif
}

// NOTE: This is useful when we want to replace an existing image without corrupting the old
//       during the image save.
QString ControllerCore::getFileNameTemp(const QString & fileName) const
{
    QString path = QFileInfo(fileName).absolutePath();

    if (QFile::exists(path) == false && QDir().mkpath(path) == false) return QString();

    QString extension = WControllerNetwork::extractUrlExtension(fileName);

    return path + "/temp_" + sk->currentDateString() + "." + extension;
}

//-------------------------------------------------------------------------------------------------
// Private static functions
//-------------------------------------------------------------------------------------------------

/* static */ bool ControllerCore::replaceFile(const QString & origin, const QString & target)
{
    QFile::remove(target);

    return WControllerFile::renameFile(origin, target);
}

//-------------------------------------------------------------------------------------------------
// QML

/* static */ void ControllerCore::registerTypes()
{
#ifndef QT_4
#ifdef SK_DEPLOY
    // SkyBase
    qmlRegisterType(QUrl("qrc:/Style.qml"),                "Sky", 1, 0, "Style");
    qmlRegisterType(QUrl("qrc:/SkyWindow.qml"),            "Sky", 1, 0, "SkyWindow");
    qmlRegisterType(QUrl("qrc:/ItemSlide.qml"),            "Sky", 1, 0, "ItemSlide");
    qmlRegisterType(QUrl("qrc:/ItemWipe.qml"),             "Sky", 1, 0, "ItemWipe");
    qmlRegisterType(QUrl("qrc:/ItemScan.qml"),             "Sky", 1, 0, "ItemScan");
    qmlRegisterType(QUrl("qrc:/LoaderSlide.qml"),          "Sky", 1, 0, "LoaderSlide");
    qmlRegisterType(QUrl("qrc:/LoaderWipe.qml"),           "Sky", 1, 0, "LoaderWipe");
    qmlRegisterType(QUrl("qrc:/AreaPanel.qml"),            "Sky", 1, 0, "AreaPanel");
    qmlRegisterType(QUrl("qrc:/AreaContextual.qml"),       "Sky", 1, 0, "AreaContextual");
    qmlRegisterType(QUrl("qrc:/RectangleBorders.qml"),     "Sky", 1, 0, "RectangleBorders");
    qmlRegisterType(QUrl("qrc:/RectangleBordersDrop.qml"), "Sky", 1, 0, "RectangleBordersDrop");
    qmlRegisterType(QUrl("qrc:/RectangleShadow.qml"),      "Sky", 1, 0, "RectangleShadow");
    qmlRegisterType(QUrl("qrc:/RectangleShadowClick.qml"), "Sky", 1, 0, "RectangleShadowClick");
    qmlRegisterType(QUrl("qrc:/RectangleTag.qml"),         "Sky", 1, 0, "RectangleTag");
    qmlRegisterType(QUrl("qrc:/ImageBarcode.qml"),         "Sky", 1, 0, "ImageBarcode");
    qmlRegisterType(QUrl("qrc:/ImageTag.qml"),             "Sky", 1, 0, "ImageTag");
    qmlRegisterType(QUrl("qrc:/CursorSvg.qml"),            "Sky", 1, 0, "CursorSvg");
    qmlRegisterType(QUrl("qrc:/CursorTouch.qml"),          "Sky", 1, 0, "CursorTouch");
    qmlRegisterType(QUrl("qrc:/TextBase.qml"),             "Sky", 1, 0, "TextBase");
    qmlRegisterType(QUrl("qrc:/TextClick.qml"),            "Sky", 1, 0, "TextClick");
    qmlRegisterType(QUrl("qrc:/TextLink.qml"),             "Sky", 1, 0, "TextLink");
    qmlRegisterType(QUrl("qrc:/TextSubtitle.qml"),         "Sky", 1, 0, "TextSubtitle");
    qmlRegisterType(QUrl("qrc:/BasePanel.qml"),            "Sky", 1, 0, "BasePanel");
    qmlRegisterType(QUrl("qrc:/BasePanelContextual.qml"),  "Sky", 1, 0, "BasePanelContextual");
    qmlRegisterType(QUrl("qrc:/BaseButton.qml"),           "Sky", 1, 0, "BaseButton");
    qmlRegisterType(QUrl("qrc:/BaseLineEdit.qml"),         "Sky", 1, 0, "BaseLineEdit");
    qmlRegisterType(QUrl("qrc:/BaseTextEdit.qml"),         "Sky", 1, 0, "BaseTextEdit");
    qmlRegisterType(QUrl("qrc:/BaseConsole.qml"),          "Sky", 1, 0, "BaseConsole");
    qmlRegisterType(QUrl("qrc:/ColumnAuto.qml"),           "Sky", 1, 0, "ColumnAuto");
    qmlRegisterType(QUrl("qrc:/BaseFlickable.qml"),        "Sky", 1, 0, "BaseFlickable");
    qmlRegisterType(QUrl("qrc:/FlickablePages.qml"),       "Sky", 1, 0, "FlickablePages");
    qmlRegisterType(QUrl("qrc:/BaseScrollBar.qml"),        "Sky", 1, 0, "BaseScrollBar");
    qmlRegisterType(QUrl("qrc:/BaseSlider.qml"),           "Sky", 1, 0, "BaseSlider");
    qmlRegisterType(QUrl("qrc:/BasePlayerBrowser.qml"),    "Sky", 1, 0, "BasePlayerBrowser");
    qmlRegisterType(QUrl("qrc:/Subtitle.qml"),             "Sky", 1, 0, "Subtitle");
    qmlRegisterType(QUrl("qrc:/AnimatedSlide.qml"),        "Sky", 1, 0, "AnimatedSlide");
    qmlRegisterType(QUrl("qrc:/AnimatedSlideImage.qml"),   "Sky", 1, 0, "AnimatedSlideImage");
    qmlRegisterType(QUrl("qrc:/AnimatedLoader.qml"),       "Sky", 1, 0, "AnimatedLoader");
    qmlRegisterType(QUrl("qrc:/CodeNumber.qml"),           "Sky", 1, 0, "CodeNumber");
    qmlRegisterType(QUrl("qrc:/CodeInput.qml"),            "Sky", 1, 0, "CodeInput");

    // SkyComponents
    qmlRegisterType(QUrl("qrc:/StyleComponents.qml"),       "Sky", 1, 0, "StyleComponents");
    qmlRegisterType(QUrl("qrc:/ViewPlaylist.qml"),          "Sky", 1, 0, "ViewPlaylist");
    qmlRegisterType(QUrl("qrc:/PageSlide.qml"),             "Sky", 1, 0, "PageSlide");
    qmlRegisterType(QUrl("qrc:/PageWipe.qml"),              "Sky", 1, 0, "PageWipe");
    qmlRegisterType(QUrl("qrc:/LineHorizontal.qml"),        "Sky", 1, 0, "LineHorizontal");
    qmlRegisterType(QUrl("qrc:/LineHorizontalDrop.qml"),    "Sky", 1, 0, "LineHorizontalDrop");
    qmlRegisterType(QUrl("qrc:/LineVertical.qml"),          "Sky", 1, 0, "LineVertical");
    qmlRegisterType(QUrl("qrc:/BorderHorizontal.qml"),      "Sky", 1, 0, "BorderHorizontal");
    qmlRegisterType(QUrl("qrc:/BorderVertical.qml"),        "Sky", 1, 0, "BorderVertical");
    qmlRegisterType(QUrl("qrc:/BorderButton.qml"),          "Sky", 1, 0, "BorderButton");
    qmlRegisterType(QUrl("qrc:/WindowScale.qml"),           "Sky", 1, 0, "WindowScale");
    qmlRegisterType(QUrl("qrc:/RectangleLogo.qml"),         "Sky", 1, 0, "RectangleLogo");
    qmlRegisterType(QUrl("qrc:/RectangleLive.qml"),         "Sky", 1, 0, "RectangleLive");
    qmlRegisterType(QUrl("qrc:/BorderImageBack.qml"),       "Sky", 1, 0, "BorderImageBack");
    qmlRegisterType(QUrl("qrc:/BorderImageScaleBack.qml"),  "Sky", 1, 0, "BorderImageScaleBack");
    qmlRegisterType(QUrl("qrc:/BorderImageShadow.qml"),     "Sky", 1, 0, "BorderImageShadow");
    qmlRegisterType(QUrl("qrc:/Icon.qml"),                  "Sky", 1, 0, "Icon");
    qmlRegisterType(QUrl("qrc:/IconOverlay.qml"),           "Sky", 1, 0, "IconOverlay");
    qmlRegisterType(QUrl("qrc:/IconLoading.qml"),           "Sky", 1, 0, "IconLoading");
    qmlRegisterType(QUrl("qrc:/TextRich.qml"),              "Sky", 1, 0, "TextRich");
    qmlRegisterType(QUrl("qrc:/TextDate.qml"),              "Sky", 1, 0, "TextDate");
    qmlRegisterType(QUrl("qrc:/TextListDefault.qml"),       "Sky", 1, 0, "TextListDefault");
    qmlRegisterType(QUrl("qrc:/Panel.qml"),                 "Sky", 1, 0, "Panel");
    qmlRegisterType(QUrl("qrc:/PanelContextual.qml"),       "Sky", 1, 0, "PanelContextual");
    qmlRegisterType(QUrl("qrc:/PanelContextualLoader.qml"), "Sky", 1, 0, "PanelContextualLoader");
    qmlRegisterType(QUrl("qrc:/PanelImage.qml"),            "Sky", 1, 0, "PanelImage");
    qmlRegisterType(QUrl("qrc:/BaseToolTip.qml"),           "Sky", 1, 0, "BaseToolTip");
    qmlRegisterType(QUrl("qrc:/SkyToolTip.qml"),            "Sky", 1, 0, "SkyToolTip");
    qmlRegisterType(QUrl("qrc:/BarWindow.qml"),             "Sky", 1, 0, "BarWindow");
    qmlRegisterType(QUrl("qrc:/BarTitle.qml"),              "Sky", 1, 0, "BarTitle");
    qmlRegisterType(QUrl("qrc:/BarTitleSmall.qml"),         "Sky", 1, 0, "BarTitleSmall");
    qmlRegisterType(QUrl("qrc:/BarTitleText.qml"),          "Sky", 1, 0, "BarTitleText");
    qmlRegisterType(QUrl("qrc:/BarSetting.qml"),            "Sky", 1, 0, "BarSetting");
    qmlRegisterType(QUrl("qrc:/BarSettingReset.qml"),       "Sky", 1, 0, "BarSettingReset");
    qmlRegisterType(QUrl("qrc:/BarProgress.qml"),           "Sky", 1, 0, "BarProgress");
    qmlRegisterType(QUrl("qrc:/BaseButtonPush.qml"),        "Sky", 1, 0, "BaseButtonPush");
    qmlRegisterType(QUrl("qrc:/BaseButtonPiano.qml"),       "Sky", 1, 0, "BaseButtonPiano");
    qmlRegisterType(QUrl("qrc:/ButtonPush.qml"),            "Sky", 1, 0, "ButtonPush");
    qmlRegisterType(QUrl("qrc:/ButtonPushIcon.qml"),        "Sky", 1, 0, "ButtonPushIcon");
    qmlRegisterType(QUrl("qrc:/ButtonPushFull.qml"),        "Sky", 1, 0, "ButtonPushFull");
    qmlRegisterType(QUrl("qrc:/ButtonPushLeft.qml"),        "Sky", 1, 0, "ButtonPushLeft");
    qmlRegisterType(QUrl("qrc:/ButtonPushLeftIcon.qml"),    "Sky", 1, 0, "ButtonPushLeftIcon");
    qmlRegisterType(QUrl("qrc:/ButtonPushLeftFull.qml"),    "Sky", 1, 0, "ButtonPushLeftFull");
    qmlRegisterType(QUrl("qrc:/ButtonPushCenter.qml"),      "Sky", 1, 0, "ButtonPushCenter");
    qmlRegisterType(QUrl("qrc:/ButtonPushCenterIcon.qml"),  "Sky", 1, 0, "ButtonPushCenterIcon");
    qmlRegisterType(QUrl("qrc:/ButtonPushCenterFull.qml"),  "Sky", 1, 0, "ButtonPushCenterFull");
    qmlRegisterType(QUrl("qrc:/ButtonPushRight.qml"),       "Sky", 1, 0, "ButtonPushRight");
    qmlRegisterType(QUrl("qrc:/ButtonPushRightIcon.qml"),   "Sky", 1, 0, "ButtonPushRightIcon");
    qmlRegisterType(QUrl("qrc:/ButtonPushRightFull.qml"),   "Sky", 1, 0, "ButtonPushRightFull");
    qmlRegisterType(QUrl("qrc:/ButtonPushOverlay.qml"),     "Sky", 1, 0, "ButtonPushOverlay");
    qmlRegisterType(QUrl("qrc:/ButtonRound.qml"),           "Sky", 1, 0, "ButtonRound");
    qmlRegisterType(QUrl("qrc:/ButtonExtra.qml"),           "Sky", 1, 0, "ButtonExtra");
    qmlRegisterType(QUrl("qrc:/ButtonExtraFull.qml"),       "Sky", 1, 0, "ButtonExtraFull");
    qmlRegisterType(QUrl("qrc:/ButtonWide.qml"),            "Sky", 1, 0, "ButtonWide");
    qmlRegisterType(QUrl("qrc:/ButtonWideFull.qml"),        "Sky", 1, 0, "ButtonWideFull");
    qmlRegisterType(QUrl("qrc:/ButtonWideExtra.qml"),       "Sky", 1, 0, "ButtonWideExtra");
    qmlRegisterType(QUrl("qrc:/ButtonWideExtraFull.qml"),   "Sky", 1, 0, "ButtonWideExtraFull");
    qmlRegisterType(QUrl("qrc:/ButtonPiano.qml"),           "Sky", 1, 0, "ButtonPiano");
    qmlRegisterType(QUrl("qrc:/ButtonPianoIcon.qml"),       "Sky", 1, 0, "ButtonPianoIcon");
    qmlRegisterType(QUrl("qrc:/ButtonPianoFull.qml"),       "Sky", 1, 0, "ButtonPianoFull");
    qmlRegisterType(QUrl("qrc:/ButtonPianoAction.qml"),     "Sky", 1, 0, "ButtonPianoAction");
    qmlRegisterType(QUrl("qrc:/ButtonPianoWindow.qml"),     "Sky", 1, 0, "ButtonPianoWindow");
    qmlRegisterType(QUrl("qrc:/ButtonPianoReset.qml"),      "Sky", 1, 0, "ButtonPianoReset");
    qmlRegisterType(QUrl("qrc:/ButtonCheck.qml"),           "Sky", 1, 0, "ButtonCheck");
    qmlRegisterType(QUrl("qrc:/ButtonCheckText.qml"),       "Sky", 1, 0, "ButtonCheckText");
    qmlRegisterType(QUrl("qrc:/ButtonCheckLabel.qml"),      "Sky", 1, 0, "ButtonCheckLabel");
    qmlRegisterType(QUrl("qrc:/ButtonImage.qml"),           "Sky", 1, 0, "ButtonImage");
    qmlRegisterType(QUrl("qrc:/ButtonImageBorders.qml"),    "Sky", 1, 0, "ButtonImageBorders");
    qmlRegisterType(QUrl("qrc:/ButtonMask.qml"),            "Sky", 1, 0, "ButtonMask");
    qmlRegisterType(QUrl("qrc:/ButtonStream.qml"),          "Sky", 1, 0, "ButtonStream");
    qmlRegisterType(QUrl("qrc:/ButtonsWindow.qml"),         "Sky", 1, 0, "ButtonsWindow");
    qmlRegisterType(QUrl("qrc:/ButtonsCheck.qml"),          "Sky", 1, 0, "ButtonsCheck");
    qmlRegisterType(QUrl("qrc:/ButtonsItem.qml"),           "Sky", 1, 0, "ButtonsItem");
    qmlRegisterType(QUrl("qrc:/BaseLabelRound.qml"),        "Sky", 1, 0, "BaseLabelRound");
    qmlRegisterType(QUrl("qrc:/LabelRound.qml"),            "Sky", 1, 0, "LabelRound");
    qmlRegisterType(QUrl("qrc:/LabelRoundAnimated.qml"),    "Sky", 1, 0, "LabelRoundAnimated");
    qmlRegisterType(QUrl("qrc:/LabelRoundIcon.qml"),        "Sky", 1, 0, "LabelRoundIcon");
    qmlRegisterType(QUrl("qrc:/LabelRoundFull.qml"),        "Sky", 1, 0, "LabelRoundFull");
    qmlRegisterType(QUrl("qrc:/LabelRoundInfo.qml"),        "Sky", 1, 0, "LabelRoundInfo");
    qmlRegisterType(QUrl("qrc:/LabelLoading.qml"),          "Sky", 1, 0, "LabelLoading");
    qmlRegisterType(QUrl("qrc:/LabelLoadingText.qml"),      "Sky", 1, 0, "LabelLoadingText");
    qmlRegisterType(QUrl("qrc:/LabelLoadingButton.qml"),    "Sky", 1, 0, "LabelLoadingButton");
    qmlRegisterType(QUrl("qrc:/LabelStream.qml"),           "Sky", 1, 0, "LabelStream");
    qmlRegisterType(QUrl("qrc:/LabelWide.qml"),             "Sky", 1, 0, "LabelWide");
    qmlRegisterType(QUrl("qrc:/SkyPopup.qml"),              "Sky", 1, 0, "SkyPopup");
    qmlRegisterType(QUrl("qrc:/SkyCheckBox.qml"),           "Sky", 1, 0, "SkyCheckBox");
    qmlRegisterType(QUrl("qrc:/CheckBoxText.qml"),          "Sky", 1, 0, "CheckBoxText");
    qmlRegisterType(QUrl("qrc:/LineEdit.qml"),              "Sky", 1, 0, "LineEdit");
    qmlRegisterType(QUrl("qrc:/LineEditCopy.qml"),          "Sky", 1, 0, "LineEditCopy");
    qmlRegisterType(QUrl("qrc:/LineEditLabel.qml"),         "Sky", 1, 0, "LineEditLabel");
    qmlRegisterType(QUrl("qrc:/LineEditValue.qml"),         "Sky", 1, 0, "LineEditValue");
    qmlRegisterType(QUrl("qrc:/LineEditBox.qml"),           "Sky", 1, 0, "LineEditBox");
    qmlRegisterType(QUrl("qrc:/LineEditBoxClear.qml"),      "Sky", 1, 0, "LineEditBoxClear");
    qmlRegisterType(QUrl("qrc:/ParagraphEdit.qml"),         "Sky", 1, 0, "ParagraphEdit");
    qmlRegisterType(QUrl("qrc:/Console.qml"),               "Sky", 1, 0, "Console");
    qmlRegisterType(QUrl("qrc:/ColumnScroll.qml"),          "Sky", 1, 0, "ColumnScroll");
    qmlRegisterType(QUrl("qrc:/BaseList.qml"),              "Sky", 1, 0, "BaseList");
    qmlRegisterType(QUrl("qrc:/List.qml"),                  "Sky", 1, 0, "List");
    qmlRegisterType(QUrl("qrc:/ListCompletion.qml"),        "Sky", 1, 0, "ListCompletion");
    qmlRegisterType(QUrl("qrc:/ListContextual.qml"),        "Sky", 1, 0, "ListContextual");
    qmlRegisterType(QUrl("qrc:/BaseGrid.qml"),              "Sky", 1, 0, "BaseGrid");
    qmlRegisterType(QUrl("qrc:/GridPlaylist.qml"),          "Sky", 1, 0, "GridPlaylist");
    qmlRegisterType(QUrl("qrc:/ScrollArea.qml"),            "Sky", 1, 0, "ScrollArea");
    qmlRegisterType(QUrl("qrc:/SkyScrollBar.qml"),          "Sky", 1, 0, "SkyScrollBar");
    qmlRegisterType(QUrl("qrc:/ScrollList.qml"),            "Sky", 1, 0, "ScrollList");
    qmlRegisterType(QUrl("qrc:/ScrollListDefault.qml"),     "Sky", 1, 0, "ScrollListDefault");
    qmlRegisterType(QUrl("qrc:/ScrollContextual.qml"),      "Sky", 1, 0, "ScrollContextual");
    qmlRegisterType(QUrl("qrc:/ScrollCompletion.qml"),      "Sky", 1, 0, "ScrollCompletion");
    qmlRegisterType(QUrl("qrc:/ScrollerVertical.qml"),      "Sky", 1, 0, "ScrollerVertical");
    qmlRegisterType(QUrl("qrc:/ScrollerList.qml"),          "Sky", 1, 0, "ScrollerList");
    qmlRegisterType(QUrl("qrc:/SkySlider.qml"),             "Sky", 1, 0, "SkySlider");
    qmlRegisterType(QUrl("qrc:/SliderVolume.qml"),          "Sky", 1, 0, "SliderVolume");
    qmlRegisterType(QUrl("qrc:/SliderStream.qml"),          "Sky", 1, 0, "SliderStream");
    qmlRegisterType(QUrl("qrc:/SliderWide.qml"),            "Sky", 1, 0, "SliderWide");
    qmlRegisterType(QUrl("qrc:/BaseTabs.qml"),              "Sky", 1, 0, "BaseTabs");
    qmlRegisterType(QUrl("qrc:/Tabs.qml"),                  "Sky", 1, 0, "Tabs");
    qmlRegisterType(QUrl("qrc:/TabsBrowser.qml"),           "Sky", 1, 0, "TabsBrowser");
    qmlRegisterType(QUrl("qrc:/TabsTrack.qml"),             "Sky", 1, 0, "TabsTrack");
    qmlRegisterType(QUrl("qrc:/TabsPlayer.qml"),            "Sky", 1, 0, "TabsPlayer");
    qmlRegisterType(QUrl("qrc:/BaseWall.qml"),              "Sky", 1, 0, "BaseWall");
    qmlRegisterType(QUrl("qrc:/Wall.qml"),                  "Sky", 1, 0, "Wall");
    qmlRegisterType(QUrl("qrc:/WallBookmarkTrack.qml"),     "Sky", 1, 0, "WallBookmarkTrack");
    qmlRegisterType(QUrl("qrc:/WallVideo.qml"),             "Sky", 1, 0, "WallVideo");
    qmlRegisterType(QUrl("qrc:/PlayerBrowser.qml"),         "Sky", 1, 0, "PlayerBrowser");
    qmlRegisterType(QUrl("qrc:/ItemList.qml"),              "Sky", 1, 0, "ItemList");
    qmlRegisterType(QUrl("qrc:/ItemGrid.qml"),              "Sky", 1, 0, "ItemGrid");
    qmlRegisterType(QUrl("qrc:/ItemTab.qml"),               "Sky", 1, 0, "ItemTab");
    qmlRegisterType(QUrl("qrc:/ItemWall.qml"),              "Sky", 1, 0, "ItemWall");

    qmlRegisterType(QUrl("qrc:/ComponentList.qml"),              "Sky", 1, 0, "ComponentList");
    qmlRegisterType(QUrl("qrc:/ComponentListFull.qml"),          "Sky", 1, 0, "ComponentListFull");
    qmlRegisterType(QUrl("qrc:/ComponentContextual.qml"),        "Sky", 1, 0, "ComponentContextual");
    qmlRegisterType(QUrl("qrc:/ComponentCompletion.qml"),        "Sky", 1, 0, "ComponentCompletion");
    qmlRegisterType(QUrl("qrc:/ComponentGrid.qml"),              "Sky", 1, 0, "ComponentGrid");
    qmlRegisterType(QUrl("qrc:/ComponentGridTrack.qml"),         "Sky", 1, 0, "ComponentGridTrack");
    qmlRegisterType(QUrl("qrc:/ComponentTab.qml"),               "Sky", 1, 0, "ComponentTab");
    qmlRegisterType(QUrl("qrc:/ComponentTabBrowser.qml"),        "Sky", 1, 0, "ComponentTabBrowser");
    qmlRegisterType(QUrl("qrc:/ComponentTabTrack.qml"),          "Sky", 1, 0, "ComponentTabTrack");
    qmlRegisterType(QUrl("qrc:/ComponentWall.qml"),              "Sky", 1, 0, "ComponentWall");
    qmlRegisterType(QUrl("qrc:/ComponentWallBookmarkTrack.qml"), "Sky", 1, 0, "ComponentWallBookmarkTrack");
    qmlRegisterType(QUrl("qrc:/ContextualCategory.qml"),         "Sky", 1, 0, "ContextualCategory");
    qmlRegisterType(QUrl("qrc:/ContextualItem.qml"),             "Sky", 1, 0, "ContextualItem");
    qmlRegisterType(QUrl("qrc:/ContextualItemCover.qml"),        "Sky", 1, 0, "ContextualItemCover");
    qmlRegisterType(QUrl("qrc:/ContextualItemConfirm.qml"),      "Sky", 1, 0, "ContextualItemConfirm");

    // Sky-runtime
    qmlRegisterType(QUrl("qrc:/StyleApplication.qml"),  "Sky", 1, 0, "StyleApplication");
    qmlRegisterType(QUrl("qrc:/Main.qml"),              "Sky", 1, 0, "Main");
    qmlRegisterType(QUrl("qrc:/Gui.qml"),               "Sky", 1, 0, "Gui");
    qmlRegisterType(QUrl("qrc:/ItemCheck.qml"),         "Sky", 1, 0, "ItemCheck");
    qmlRegisterType(QUrl("qrc:/BackgroundLink.qml"),    "Sky", 1, 0, "BackgroundLink");
    qmlRegisterType(QUrl("qrc:/TextDefault.qml"),       "Sky", 1, 0, "TextDefault");
    qmlRegisterType(QUrl("qrc:/TextDefaultLink.qml"),   "Sky", 1, 0, "TextDefaultLink");
    qmlRegisterType(QUrl("qrc:/TextEditCopy.qml"),      "Sky", 1, 0, "TextEditCopy");
    qmlRegisterType(QUrl("qrc:/RowRecent.qml"),         "Sky", 1, 0, "RowRecent");
    qmlRegisterType(QUrl("qrc:/RowCheck.qml"),          "Sky", 1, 0, "RowCheck");
    qmlRegisterType(QUrl("qrc:/PanelAssociate.qml"),    "Sky", 1, 0, "PanelAssociate");
    qmlRegisterType(QUrl("qrc:/PanelInstall.qml"),      "Sky", 1, 0, "PanelInstall");
    qmlRegisterType(QUrl("qrc:/PageDefault.qml"),       "Sky", 1, 0, "PageDefault");
    qmlRegisterType(QUrl("qrc:/PageWelcome.qml"),       "Sky", 1, 0, "PageWelcome");
    qmlRegisterType(QUrl("qrc:/PageBrowse.qml"),        "Sky", 1, 0, "PageBrowse");
    qmlRegisterType(QUrl("qrc:/PageConsole.qml"),       "Sky", 1, 0, "PageConsole");
    qmlRegisterType(QUrl("qrc:/PageScript.qml"),        "Sky", 1, 0, "PageScript");
    qmlRegisterType(QUrl("qrc:/PageScriptDefault.qml"), "Sky", 1, 0, "PageScriptDefault");
#else
#ifdef Q_OS_MACOS
    QDir dir(QDir::currentPath() + "/../../..");
#else
    QDir dir(QDir::currentPath());
#endif

    QStringList list = dir.entryList(QStringList() << "*.qml", QDir::Files);

    QString base = dir.absolutePath() + '/';

    foreach (const QString & path, list)
    {
        QString name = path.left(path.size() - 4);

        qmlRegisterType(QUrl::fromLocalFile(base + path), "Sky", 1, 0, name.C_UTF);
    }
#endif
#endif // QT_4
}

/* static */ QString ControllerCore::qmlExtractFunction(const QString & qml, const QString & match)
{
    int indexA = qml.indexOf(match);

    if (indexA == -1) return QString();

    int indexB = qml.indexOf('{', indexA);

    if (indexB == -1) return QString();

    int depth = 0;

    while (indexB < qml.length())
    {
        QChar character = qml.at(indexB);

        if (character == '{')
        {
            depth++;

            indexB++;

            continue;
        }

        if (character == '}')
        {
            depth--;

            if (depth == 0)
            {
                return qml.mid(indexA, indexB - indexA + 1);
            }
        }

        indexB++;
    }

    return QString();
}

//-------------------------------------------------------------------------------------------------
// Private slots
//-------------------------------------------------------------------------------------------------

void ControllerCore::onLoaded()
{
    createIndex();
}

void ControllerCore::onIndexLoaded()
{
    disconnect(_index, SIGNAL(loaded()), this, SLOT(onIndexLoaded()));

    // NOTE: The '--index' url does not support updates.
    if (_urlIndex.isEmpty() == false) return;

#if defined(SK_BACKEND_LOCAL) && defined(SK_DEPLOY) == false
    // NOTE: This makes sure that we have the latest local vbml loaded.
    resetBackends();

    // NOTE: We want to reload backends when the folder changes.
    _watcher.addFolder(WControllerFile::applicationPath(PATH_BACKEND));

    connect(&_watcher, SIGNAL(foldersModified(const QString &, const QStringList &)),
            this,      SLOT(resetBackends()));
#else
    _index->update();
#endif
}

void ControllerCore::onReload()
{
    if (_index == NULL) return;

    _index->clearCache();

    _index->reload();

    _index->reloadBackends();

    WBackendUniversal::clearCache();
}

void ControllerCore::onBashFinished(const WBashManagerResult & result)
{
    emit bashFinished(WBashManager::resultToMap(result));
}

void ControllerCore::onComplete(bool ok)
{
    WControllerFileReply * reply = static_cast<WControllerFileReply *> (sender());

    if (_replies.contains(reply) == false) return;

    ControllerCoreFile file = _replies.take(reply);

    QString target = file.target;

    if (ok) ok = replaceFile(file.origin, target);

    // NOTE: An asynchronous save is done once the file sits under its name, so whoever reads it
    //       is told here rather than when the save started.
    emit imageSaved(ok, target);
}

void ControllerCore::onRecent(const QStringList & recents)
{
    _recents = recents;

    emit recentsChanged();
}

void ControllerCore::onFilesModified(const QString & path, const QStringList & fileNames)
{
    QStringList list;

    QString base = path + '/';

    foreach (const QString & name, fileNames)
    {
        list.append(base + name);
    }

    emit refresh(list);
}

void ControllerCore::onLocaleChanged()
{
    qApp->removeTranslator(_translator);

    clearTranslators();

    QString path = getPathLocale(sk->locale());

    if (QFile::exists(path) && _translator->load(path))
    {
        qApp->installTranslator(_translator);
    }
}

//-------------------------------------------------------------------------------------------------
// Properties
//-------------------------------------------------------------------------------------------------

#ifdef SK_DESKTOP

QString ControllerCore::argument() const
{
    return _argument;
}

QStringList ControllerCore::arguments() const
{
    return _arguments;
}

#endif

/* static */ int ControllerCore::code()
{
    return _code;
}

void ControllerCore::setCode(int code)
{
    _code = code;
}

QString ControllerCore::source() const
{
    return _source;
}

void ControllerCore::setSource(const QString & source)
{
    // NOTE: fromNativeSeparators is important for fileBaseName.
    QString string = QDir::fromNativeSeparators(source);

    if (_source == string) return;

    _source = string;

    _watcher.clearFiles();

    if (_script)
    {
        _script->clear();
    }
    else _script = new DataScript(this);

    if (string.isEmpty() == false)
    {
        updateDefines();

        if (loadData(_script, QDir::fromNativeSeparators(string)))
        {
            applyTranslators(_script->getLocaleFiles());

            saveRecent(string);

            _watcher.addFile(string);
        }
    }

    emit sourceChanged();
}

QString ControllerCore::path() const
{
    return WControllerFile::folderPath(_source);
}

QString ControllerCore::pathBin() const
{
    return _pathBin;
}

QString ControllerCore::pathShots() const
{
    return _path + "/screenshots";
}

int ControllerCore::count() const
{
    if (_script)
    {
        return _script->count();
    }
    else return 0;
}

QString ControllerCore::name() const
{
    if (_script)
    {
        return _script->name();
    }
    else return tr("Sky-runtime");
}

int ControllerCore::libraryCount() const
{
    return _library.count();
}

QStringList ControllerCore::recents() const
{
    return _recents;
}

#if defined(SK_DESKTOP) && defined(SK_CONSOLE) == false

bool ControllerCore::associateSky() const
{
    return (Sk::typeIsAssociated("sky") && Sk::typeIsAssociated("skz"));
}

void ControllerCore::setAssociateSky(bool associate)
{
    if (Sk::associateType("sky", associate) != associate) return;
    if (Sk::associateType("skz", associate) != associate) return;

    emit associateSkyChanged();
}

#endif

#include "ControllerCore.moc"

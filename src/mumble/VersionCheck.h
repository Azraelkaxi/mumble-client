// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_VERSIONCHECK_H_
#define MUMBLE_MUMBLE_VERSIONCHECK_H_

#include <QFutureWatcher>
#include <QtCore/QByteArray>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QUrl>

class QDialog;
class QFile;
class QLabel;
class QNetworkReply;
class QProgressBar;
class QPushButton;

class VersionCheck : public QObject {
private:
	Q_OBJECT
	Q_DISABLE_COPY(VersionCheck)

	QFutureWatcher< void > m_preparationWatcher;
	QUrl m_requestURL;
	bool m_interactive = false;
#ifdef Q_OS_WIN
	QPointer< QNetworkReply > m_downloadReply;
	QPointer< QDialog > m_downloadDialog;
	QFile *m_partFile               = nullptr;
	QLabel *m_downloadStatus        = nullptr;
	QLabel *m_downloadDetail        = nullptr;
	QProgressBar *m_downloadBar     = nullptr;
	QPushButton *m_downloadButton   = nullptr;
	QPushButton *m_laterButton      = nullptr;
	QUrl m_installerUrl;
	QString m_downloadPath;
	QString m_partPath;
	bool m_downloadCanceled = false;
	bool m_keepInstaller    = false;
	bool m_writeFailed = false;

	void promptUpdate(const QString &notes, const QUrl &fetch);
	void onUpdateAccepted();
	void beginInstallerDownload();
	void onDownloadReadyRead();
	void onDownloadProgress(qint64 received, qint64 total);
	void onDownloadFinished();
	void launchDownloadedInstaller();
	void showDownloadResult(const QString &status, const QString &detail, bool failed);
	void onUpdateDialogFinished();
#endif
protected slots:
	void performRequest();
public slots:
	void fetched(QByteArray data, QUrl url);

public:
	VersionCheck(bool autocheck, QObject *parent = nullptr, bool focus = false);
};

#endif

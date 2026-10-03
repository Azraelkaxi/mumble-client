// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "VersionCheck.h"

#include "MainWindow.h"
#include "NetworkConfig.h"
#include "Utils.h"
#include "WebFetch.h"
#include "Global.h"

#ifdef Q_OS_WIN
#	include "win.h"
#endif

#include <QtCore/QEventLoop>
#include <QtCore/QFile>
#include <QtCore/QUrlQuery>
#include <QtGui/QFont>
#include <QtNetwork/QNetworkReply>
#include <QtWidgets/QDialog>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtXml/QDomDocument>

#include <QtConcurrent/QtConcurrent>

#ifdef Q_OS_WIN
#	include <shellapi.h>
#endif

VersionCheck::VersionCheck(bool autocheck, QObject *p, bool focus)
	: QObject(p), m_preparationWatcher(), m_interactive(!autocheck && !focus) {
	connect(&m_preparationWatcher, &QFutureWatcher< void >::finished, this, &VersionCheck::performRequest);

	QFuture< void > future = QtConcurrent::run([this, autocheck, focus]() {
		m_requestURL.setPath(focus ? QLatin1String("/v1/banner") : QLatin1String("/v1/version-check"));

		QList< QPair< QString, QString > > queryItems;
		queryItems << qMakePair(QString::fromLatin1("ver"),
								QString::fromLatin1(QUrl::toPercentEncoding(Version::getRelease())));
#if defined(Q_OS_WIN)
#	if defined(Q_OS_WIN64)
		queryItems << qMakePair(QString::fromLatin1("os"), QString::fromLatin1("WinX64"));
#	else
		queryItems << qMakePair(QString::fromLatin1("os"), QString::fromLatin1("Win32"));
#	endif
#elif defined(Q_OS_MAC)
		queryItems << qMakePair(QString::fromLatin1("os"), QString::fromLatin1("MacOSX"));
#else
		queryItems << qMakePair(QString::fromLatin1("os"), QString::fromLatin1("Unix"));
#endif
		if (!Global::get().s.bUsage)
			queryItems << qMakePair(QString::fromLatin1("nousage"), QString::fromLatin1("1"));
		if (autocheck)
			queryItems << qMakePair(QString::fromLatin1("auto"), QString::fromLatin1("1"));

		queryItems << qMakePair(QString::fromLatin1("locale"), Global::get().s.qsLanguage.isEmpty()
																   ? QLocale::system().name()
																   : Global::get().s.qsLanguage);

		QFile f(qApp->applicationFilePath());
		if (!f.open(QIODevice::ReadOnly)) {
			qWarning("VersionCheck: Failed to open binary");
		} else {
			QByteArray a = f.readAll();
			if (a.size() < 1) {
				qWarning("VersionCheck: suspiciously small binary");
			} else {
				QCryptographicHash qch(QCryptographicHash::Sha1);
				qch.addData(a);
				queryItems << qMakePair(QString::fromLatin1("sha1"), QString::fromLatin1(qch.result().toHex()));
			}
		}

		QUrlQuery query;
		query.setQueryItems(queryItems);
		m_requestURL.setQuery(query);
	});

	m_preparationWatcher.setFuture(future);
}

void VersionCheck::performRequest() {
	WebFetch::fetch(QLatin1String("update"), m_requestURL, this, SLOT(fetched(QByteArray, QUrl)));
}

#ifdef Q_OS_WIN
static QString snapshotsDirectory() {
	const QString dir = Global::get().qdBasePath.absoluteFilePath(QLatin1String("Snapshots"));
	QDir().mkpath(dir);
	return dir;
}

static bool launchInstaller(const QString &filename) {
	SHELLEXECUTEINFOW execinfo;
	const std::wstring filenative = filename.toStdWString();
	const std::wstring dirnative  = QDir::toNativeSeparators(QDir::tempPath()).toStdWString();
	ZeroMemory(&execinfo, sizeof(execinfo));
	execinfo.cbSize      = sizeof(execinfo);
	execinfo.lpFile      = filenative.c_str();
	execinfo.lpDirectory = dirnative.c_str();
	execinfo.nShow       = SW_NORMAL;

	if (!ShellExecuteExW(&execinfo)) {
		return false;
	}

	Global::get().mw->forceQuit = true;
	qApp->closeAllWindows();
	return true;
}

static QString formatBytes(qint64 bytes) {
	if (bytes < 0) {
		bytes = 0;
	}
	if (bytes < 1024 * 1024) {
		return QString::number(bytes / 1024.0, 'f', 0) + QLatin1String(" KB");
	}
	return QString::number(bytes / (1024.0 * 1024.0), 'f', 1) + QLatin1String(" MB");
}
#endif

void VersionCheck::fetched(QByteArray a, QUrl url) {
	if (a.isNull()) {
		const QString message = tr("Mumble failed to retrieve version information from the update server (%1).")
									.arg(QLatin1String("http://122.51.50.121"));
		if (m_interactive) {
			QMessageBox::warning(Global::get().mw, tr("Check for updates"), message);
		} else {
			Global::get().mw->msgBox(message);
		}
		deleteLater();
		return;
	}
	if (a.isEmpty()) {
		if (m_interactive) {
			QMessageBox::information(Global::get().mw, tr("Check for updates"), tr("You are using the latest version."));
		}
		deleteLater();
		return;
	}

	if (url.path() == QLatin1String("/v1/banner")) {
		Global::get().mw->msgBox(QString::fromUtf8(a));
		deleteLater();
		return;
	}

#ifdef Q_OS_WIN
	if (url.path() == QLatin1String("/v1/version-check")) {
		QDomDocument qdd;
		// The update body may contain several sibling paragraphs. Wrap them so the
		// XML parser keeps the download link instead of stopping after the first <p>.
		const QByteArray xml = QByteArrayLiteral("<update>") + a + QByteArrayLiteral("</update>");
		qdd.setContent(xml);

		QString notes;
		QUrl fetch;
		const QDomElement root = qdd.documentElement();
		for (QDomElement paragraph = root.firstChildElement(QLatin1String("p")); !paragraph.isNull();
			 paragraph             = paragraph.nextSiblingElement(QLatin1String("p"))) {
			const QDomElement anchor = paragraph.firstChildElement(QLatin1String("a"));
			QString text          = paragraph.text().trimmed();
			if (!anchor.isNull()) {
				fetch = QUrl(anchor.attribute(QLatin1String("href")));
				const QString linkText = anchor.text().trimmed();
				if (!linkText.isEmpty() && text.endsWith(linkText)) {
					text.chop(linkText.size());
					text = text.trimmed();
				}
			}
			if (!text.isEmpty()) {
				notes = text;
			}
		}

		const bool absoluteDownload = fetch.scheme() == QLatin1String("http") || fetch.scheme() == QLatin1String("https");
		if (!absoluteDownload) {
			fetch.setHost(QString());
			fetch.setScheme(QString());
		}
		if (!fetch.isValid() || fetch.path().isEmpty()) {
			if (m_interactive) {
				QMessageBox::information(Global::get().mw, tr("Check for updates"),
										 notes.isEmpty() ? tr("You are using the latest version.") : notes);
			} else {
				Global::get().mw->msgBox(QString::fromUtf8(a));
			}
			deleteLater();
			return;
		}

		promptUpdate(notes, fetch);
		return;
	} else {
		const QString filename = QDir(snapshotsDirectory()).absoluteFilePath(QFileInfo(url.path()).fileName());
		QFile qf(filename);
		if (qf.open(QIODevice::WriteOnly)) {
			qf.write(a);
			qf.close();
			if (m_interactive) {
				if (!launchInstaller(filename)) {
					QMessageBox::warning(Global::get().mw, tr("Check for updates"),
										 tr("Failed to launch snapshot installer."));
				}
			} else {
				new VersionCheck(true, Global::get().mw);
			}
		} else if (m_interactive) {
			QMessageBox::warning(Global::get().mw, tr("Check for updates"), tr("Failed to write new version to disk."));
		} else {
			Global::get().mw->msgBox(tr("Failed to write new version to disk."));
		}
	}
#else
	Q_UNUSED(url);
	Global::get().mw->msgBox(QString::fromUtf8(a));
#endif

	deleteLater();
}

#ifdef Q_OS_WIN
void VersionCheck::promptUpdate(const QString &notes, const QUrl &fetch) {
	m_installerUrl = fetch;
	if (m_installerUrl.scheme().isEmpty() || m_installerUrl.host().isEmpty()) {
		m_installerUrl.setScheme(QLatin1String("http"));
		m_installerUrl.setHost(QLatin1String("122.51.50.121"));
	}

	m_downloadCanceled = false;
	m_writeFailed      = false;
	m_downloadPath     = QDir(snapshotsDirectory()).absoluteFilePath(QFileInfo(m_installerUrl.path()).fileName());
	m_partPath         = m_downloadPath + QLatin1String(".part");
	m_keepInstaller    = QFileInfo(m_downloadPath).size() > (8 * 1024 * 1024);

	auto *dialog = new QDialog(Global::get().mw);
	dialog->setWindowTitle(tr("New version"));
	dialog->setWindowModality(Qt::ApplicationModal);
	dialog->setMinimumWidth(440);
	dialog->setAttribute(Qt::WA_DeleteOnClose);

	const QString heading =
		!notes.isEmpty()
			? notes
			: (m_keepInstaller ? tr("The installer is already downloaded. Install it now?")
							   : tr("A new version is available. Download and install it now?"));
	m_downloadStatus = new QLabel(heading, dialog);
	m_downloadStatus->setWordWrap(true);
	QFont statusFont = m_downloadStatus->font();
	statusFont.setBold(true);
	m_downloadStatus->setFont(statusFont);

	m_downloadBar = new QProgressBar(dialog);
	m_downloadBar->setRange(0, 100);
	m_downloadBar->setValue(0);
	m_downloadBar->setVisible(false);

	m_downloadDetail = new QLabel(QFileInfo(m_downloadPath).fileName(), dialog);
	m_downloadDetail->setWordWrap(true);

	m_laterButton    = new QPushButton(tr("Later"), dialog);
	m_downloadButton = new QPushButton(m_keepInstaller ? tr("Install now") : tr("Download and install"), dialog);
	m_downloadButton->setDefault(true);

	auto *layout = new QVBoxLayout(dialog);
	layout->setContentsMargins(16, 16, 16, 16);
	layout->setSpacing(10);
	layout->addWidget(m_downloadStatus);
	layout->addWidget(m_downloadBar);
	layout->addWidget(m_downloadDetail);

	auto *buttons = new QHBoxLayout();
	buttons->addStretch(1);
	buttons->addWidget(m_laterButton);
	buttons->addWidget(m_downloadButton);
	layout->addLayout(buttons);

	m_downloadDialog = dialog;
	connect(m_downloadButton, &QPushButton::clicked, this, &VersionCheck::onUpdateAccepted);
	connect(m_laterButton, &QPushButton::clicked, dialog, &QDialog::reject);
	connect(dialog, &QDialog::finished, this, &VersionCheck::onUpdateDialogFinished);
	dialog->show();
	dialog->raise();
	dialog->activateWindow();
}

void VersionCheck::onUpdateAccepted() {
	if (m_keepInstaller && QFileInfo::exists(m_downloadPath)) {
		launchDownloadedInstaller();
		return;
	}
	beginInstallerDownload();
}

void VersionCheck::beginInstallerDownload() {
	m_downloadCanceled = false;
	m_writeFailed      = false;
	m_keepInstaller    = false;
	QFile::remove(m_partPath);

	if (m_partFile) {
		m_partFile->close();
		m_partFile->deleteLater();
		m_partFile = nullptr;
	}
	m_partFile = new QFile(m_partPath, this);
	if (!m_partFile->open(QIODevice::WriteOnly)) {
		showDownloadResult(tr("Download failed."), tr("Failed to write new version to disk."), true);
		return;
	}

	if (m_downloadStatus) {
		m_downloadStatus->setText(tr("Connecting to %1…").arg(m_installerUrl.host()));
	}
	if (m_downloadBar) {
		m_downloadBar->setVisible(true);
		m_downloadBar->setRange(0, 0);
		m_downloadBar->setTextVisible(false);
	}
	if (m_downloadButton) {
		m_downloadButton->setEnabled(false);
	}
	if (m_laterButton) {
		m_laterButton->setText(tr("Cancel"));
	}

	m_downloadReply = Network::get(m_installerUrl);
	connect(m_downloadReply, &QNetworkReply::readyRead, this, &VersionCheck::onDownloadReadyRead);
	connect(m_downloadReply, &QNetworkReply::downloadProgress, this, &VersionCheck::onDownloadProgress);
	connect(m_downloadReply, &QNetworkReply::finished, this, &VersionCheck::onDownloadFinished);
}

void VersionCheck::onDownloadProgress(qint64 received, qint64 total) {
	if (!m_downloadBar || m_downloadCanceled) {
		return;
	}

	if (m_downloadStatus) {
		m_downloadStatus->setText(tr("Downloading %1").arg(QFileInfo(m_downloadPath).fileName()));
	}
	if (total > 0) {
		m_downloadBar->setRange(0, 100);
		m_downloadBar->setValue(static_cast< int >((received * 100) / total));
		m_downloadBar->setTextVisible(true);
		m_downloadBar->setFormat(QLatin1String("%p%"));
		if (m_downloadDetail) {
			m_downloadDetail->setText(tr("%1 / %2").arg(formatBytes(received), formatBytes(total)));
		}
	} else {
		m_downloadBar->setRange(0, 0);
		m_downloadBar->setTextVisible(false);
		if (m_downloadDetail) {
			m_downloadDetail->setText(tr("Received %1").arg(formatBytes(received)));
		}
	}
}

void VersionCheck::onDownloadReadyRead() {
	if (!m_downloadReply || !m_partFile || m_downloadCanceled || m_writeFailed) {
		return;
	}

	const QByteArray chunk = m_downloadReply->readAll();
	if (!chunk.isEmpty() && m_partFile->write(chunk) != static_cast< qint64 >(chunk.size())) {
		m_writeFailed = true;
		m_downloadReply->abort();
	}
}

void VersionCheck::showDownloadResult(const QString &status, const QString &detail, bool failed) {
	if (m_downloadStatus) {
		m_downloadStatus->setText(status);
	}
	if (m_downloadDetail && !detail.isEmpty()) {
		m_downloadDetail->setText(detail);
	}
	if (!failed) {
		return;
	}

	if (m_downloadButton) {
		m_downloadButton->setEnabled(false);
	}
	if (m_laterButton) {
		m_laterButton->setEnabled(true);
		m_laterButton->setText(tr("Close"));
	}
	if (m_downloadBar) {
		m_downloadBar->setRange(0, 100);
		m_downloadBar->setValue(0);
		m_downloadBar->setTextVisible(false);
	}
}

void VersionCheck::launchDownloadedInstaller() {
	showDownloadResult(tr("Starting installer…"), QFileInfo(m_downloadPath).fileName(), false);
	if (m_downloadBar) {
		m_downloadBar->setVisible(true);
		m_downloadBar->setRange(0, 100);
		m_downloadBar->setValue(100);
		m_downloadBar->setTextVisible(true);
	}
	if (m_downloadButton) {
		m_downloadButton->setEnabled(false);
	}
	if (m_laterButton) {
		m_laterButton->setEnabled(false);
	}
	qApp->processEvents(QEventLoop::ExcludeUserInputEvents);

	m_keepInstaller = true;
	if (!launchInstaller(m_downloadPath)) {
		showDownloadResult(tr("Download failed."), tr("Failed to launch snapshot installer."), true);
	}
}

void VersionCheck::onDownloadFinished() {
	auto *reply = qobject_cast< QNetworkReply * >(sender());
	if (m_downloadReply == reply) {
		m_downloadReply = nullptr;
	}

	if (m_partFile) {
		if (reply && !m_downloadCanceled && !m_writeFailed) {
			const QByteArray tail = reply->readAll();
			if (!tail.isEmpty() && m_partFile->write(tail) != static_cast< qint64 >(tail.size())) {
				m_writeFailed = true;
			}
		}
		m_partFile->close();
	}
	if (reply) {
		reply->deleteLater();
	}

	if (m_downloadCanceled) {
		QFile::remove(m_partPath);
		return;
	}
	if (m_writeFailed || !reply || reply->error() != QNetworkReply::NoError || QFileInfo(m_partPath).size() <= 0) {
		QFile::remove(m_partPath);
		const QString detail = m_writeFailed || !reply ? tr("Failed to write new version to disk.") : reply->errorString();
		showDownloadResult(tr("Download failed."), detail, true);
		return;
	}

	QFile::remove(m_downloadPath);
	if (!QFile::rename(m_partPath, m_downloadPath)) {
		QFile::remove(m_partPath);
		showDownloadResult(tr("Download failed."), tr("Failed to write new version to disk."), true);
		return;
	}

	m_keepInstaller = true;
	launchDownloadedInstaller();
}

void VersionCheck::onUpdateDialogFinished() {
	if (m_downloadReply) {
		m_downloadCanceled = true;
		QNetworkReply *reply = m_downloadReply;
		m_downloadReply      = nullptr;
		reply->abort();
		reply->deleteLater();
	}
	if (m_partFile) {
		m_partFile->close();
	}
	if (!m_keepInstaller) {
		QFile::remove(m_partPath);
	}
	deleteLater();
}
#endif

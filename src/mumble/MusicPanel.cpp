// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "MusicPanel.h"

#include <QDesktopServices>
#include <QLabel>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

#ifdef USE_WEBENGINE
#	include <QWebEngineSettings>
#	include <QWebEngineView>
#endif
#ifdef USE_WEBVIEW2
#	include "WebView2Host.h"
#endif

MusicPanel::MusicPanel(QWidget *parent) : QDockWidget(parent) {
	setObjectName(QLatin1String("qdwMusic"));
	setWindowTitle(tr("Music"));
	setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);

#ifdef USE_WEBVIEW2
	m_webView2 = new WebView2Host(this);
	connect(m_webView2, &WebView2Host::loadFailed, this, &MusicPanel::showBrowserFallback);
	setWidget(m_webView2);
#elif defined(USE_WEBENGINE)
	m_webView = new QWebEngineView(this);
	m_webView->settings()->setAttribute(QWebEngineSettings::JavascriptEnabled, true);
	m_webView->settings()->setAttribute(QWebEngineSettings::LocalStorageEnabled, true);
	setWidget(m_webView);
#else
	setupPlaceholder(
		tr("No embedded browser is available in this build.\nThe music panel will open in your system browser."));
#endif
}

void MusicPanel::setupPlaceholder(const QString &message) {
	QWidget *placeholder = new QWidget(this);
	QVBoxLayout *layout  = new QVBoxLayout(placeholder);
	layout->setContentsMargins(16, 16, 16, 16);
	QLabel *label = new QLabel(message, placeholder);
	label->setWordWrap(true);
	label->setAlignment(Qt::AlignCenter);
	m_openButton = new QPushButton(tr("Open music panel"), placeholder);
	layout->addStretch();
	layout->addWidget(label);
	layout->addWidget(m_openButton, 0, Qt::AlignCenter);
	layout->addStretch();
	connect(m_openButton, &QPushButton::clicked, this, &MusicPanel::openInBrowser);
	setWidget(placeholder);
}

void MusicPanel::showBrowserFallback(const QString &reason) {
	if (m_openButton) {
		return;
	}

	QWidget *old = widget();
#ifdef USE_WEBVIEW2
	m_webView2 = nullptr;
#endif
	const QString message =
		tr("Unable to embed the music panel.\n%1\nThe page can still be opened in your system browser.").arg(reason);
	setupPlaceholder(message);
	delete old;
}

void MusicPanel::navigate(const QUrl &url) {
	m_url = url;
#ifdef USE_WEBVIEW2
	if (m_webView2 && url.isValid()) {
		m_webView2->navigate(url);
	}
#endif
#ifdef USE_WEBENGINE
	if (m_webView && url.isValid()) {
		m_webView->load(url);
	}
#endif
}

QUrl MusicPanel::currentUrl() const {
	return m_url;
}

void MusicPanel::openInBrowser() {
	if (m_url.isValid()) {
		QDesktopServices::openUrl(m_url);
	}
}

void MusicPanel::reload() {
	if (!m_url.isValid()) {
		return;
	}
#ifdef USE_WEBVIEW2
	if (m_webView2) {
		m_webView2->reload();
		return;
	}
#endif
#ifdef USE_WEBENGINE
	if (m_webView) {
		m_webView->load(m_url);
		return;
	}
#endif
	openInBrowser();
}

// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_MUSICPANEL_H_
#define MUMBLE_MUMBLE_MUSICPANEL_H_

#include <QDockWidget>
#include <QUrl>

class QPushButton;

#ifdef USE_WEBENGINE
class QWebEngineView;
#endif
#ifdef USE_WEBVIEW2
class WebView2Host;
#endif

class MusicPanel : public QDockWidget {
	Q_OBJECT
	Q_DISABLE_COPY(MusicPanel)

public:
	explicit MusicPanel(QWidget *parent = nullptr);

	void navigate(const QUrl &url);
	QUrl currentUrl() const;

public slots:
	void openInBrowser();
	void reload();

private slots:
	void showBrowserFallback(const QString &reason);

private:
	void setupPlaceholder(const QString &message);

	QUrl m_url;
	QPushButton *m_openButton = nullptr;
#ifdef USE_WEBENGINE
	QWebEngineView *m_webView = nullptr;
#endif
#ifdef USE_WEBVIEW2
	WebView2Host *m_webView2 = nullptr;
#endif
};

#endif

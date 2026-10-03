// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_MUSICPANEL_H_
#define MUMBLE_MUMBLE_MUSICPANEL_H_

#include <QFrame>
#include <QUrl>

class QLabel;
class QPushButton;
class QStackedWidget;

#ifdef USE_WEBENGINE
class QWebEngineView;
#endif
#ifdef USE_WEBVIEW2
class WebView2Host;
#endif

class MusicPanel : public QFrame {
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
	void buildHeader();

	QUrl m_url;
	QStackedWidget *m_stack     = nullptr;
	QWidget *m_placeholder      = nullptr;
	QLabel *m_placeholderLabel  = nullptr;
	QPushButton *m_openButton   = nullptr;
	bool m_fallbackShown        = false;
#ifdef USE_WEBENGINE
	QWebEngineView *m_webView = nullptr;
#endif
#ifdef USE_WEBVIEW2
	WebView2Host *m_webView2 = nullptr;
#endif
};

#endif

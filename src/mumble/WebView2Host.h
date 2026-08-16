// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_WEBVIEW2HOST_H_
#define MUMBLE_MUMBLE_WEBVIEW2HOST_H_

#include <QUrl>
#include <QWidget>

struct ICoreWebView2;
struct ICoreWebView2Controller;
struct ICoreWebView2Environment;

class WebView2Host : public QWidget {
	Q_OBJECT
	Q_DISABLE_COPY(WebView2Host)

public:
	explicit WebView2Host(QWidget *parent = nullptr);
	~WebView2Host() override;

	void navigate(const QUrl &url);
	void reload();
	bool isReady() const;

signals:
	void initialized();
	void loadFailed(const QString &reason);

protected:
	void showEvent(QShowEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	bool event(QEvent *event) override;

private:
	void start();
	void updateBounds();
	void releaseWebView();
	void onEnvironmentCreated(long errorCode, ICoreWebView2Environment *environment);
	void onControllerCreated(long errorCode, ICoreWebView2Controller *controller);

	QUrl m_pendingUrl;
	bool m_started       = false;
	bool m_alive         = true;
	ICoreWebView2Environment *m_environment = nullptr;
	ICoreWebView2Controller *m_controller   = nullptr;
	ICoreWebView2 *m_webView                = nullptr;
};

#endif

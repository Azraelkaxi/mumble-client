// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_CHATVIEW_H_
#define MUMBLE_MUMBLE_CHATVIEW_H_

#include <QWidget>

class ChatbarTextEdit;
class ChatModel;
class QLabel;
class QListView;

class ChatView : public QWidget {
	Q_OBJECT
	Q_DISABLE_COPY(ChatView)

public:
	ChatView(ChatbarTextEdit *chatEdit, QWidget *parent = nullptr);

	ChatModel *model() const;
	ChatbarTextEdit *chatEdit() const;
	void setHeaderText(const QString &text);

protected:
	void resizeEvent(QResizeEvent *event) override;

private slots:
	void onRowsInserted(const QModelIndex &parent, int first, int last);

private:
	ChatModel *m_model;
	QLabel *m_header;
	QListView *m_listView;
	ChatbarTextEdit *m_chatEdit;

	void scrollToBottom();
};

#endif

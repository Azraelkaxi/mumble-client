// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_CHATMODEL_H_
#define MUMBLE_MUMBLE_CHATMODEL_H_

#include <QAbstractListModel>
#include <QDateTime>
#include <QPixmap>
#include <QString>
#include <QVector>

class ClientUser;

struct ChatEntry {
	enum class Type { Chat, Private, System };

	Type type            = Type::Chat;
	QString senderName;
	QString html;
	QString plain;
	QDateTime timestamp;
	unsigned int session = 0;
	bool ownMessage      = false;
	QPixmap avatar;
};

class ChatModel : public QAbstractListModel {
	Q_OBJECT
	Q_DISABLE_COPY(ChatModel)

public:
	enum ChatRoles {
		TypeRole = Qt::UserRole + 1,
		SenderNameRole,
		HtmlRole,
		PlainRole,
		TimestampRole,
		SessionRole,
		OwnMessageRole,
		AvatarRole
	};

	explicit ChatModel(QObject *parent = nullptr);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QHash< int, QByteArray > roleNames() const override;

	void append(ChatEntry entry);
	void clear();

	static QPixmap avatarFor(ClientUser *user, const QString &name);
	static QString htmlToPlain(const QString &html);

private:
	QVector< ChatEntry > m_entries;

	void trimToLimit();
};

#endif

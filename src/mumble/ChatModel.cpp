// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "ChatModel.h"

#include "ClientUser.h"
#include "Global.h"
#include "Settings.h"

#include <QColor>
#include <QPainter>
#include <QPainterPath>
#include <QTextDocumentFragment>

#include <utility>

namespace {
QPixmap letterAvatar(const QString &name, int size) {
	QPixmap pixmap(size, size);
	pixmap.fill(Qt::transparent);

	uint hash = qHash(name);
	const QColor bg(static_cast< int >(hash & 0x7F) + 60, static_cast< int >((hash >> 8) & 0x7F) + 60,
					static_cast< int >((hash >> 16) & 0x7F) + 60);

	QPainter painter(&pixmap);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.setPen(Qt::NoPen);
	painter.setBrush(bg);
	painter.drawEllipse(0, 0, size, size);

	QString letter = name.trimmed();
	if (!letter.isEmpty()) {
		letter = letter.left(1).toUpper();
	} else {
		letter = QLatin1String("?");
	}

	painter.setPen(Qt::white);
	QFont font = painter.font();
	font.setPixelSize(size / 2);
	font.setBold(true);
	painter.setFont(font);
	painter.drawText(QRect(0, 0, size, size), Qt::AlignCenter, letter);
	return pixmap;
}

QPixmap circularPixmap(const QPixmap &source, int size) {
	QPixmap scaled = source.scaled(size, size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
	QPixmap result(size, size);
	result.fill(Qt::transparent);

	QPainter painter(&result);
	painter.setRenderHint(QPainter::Antialiasing);
	QPainterPath path;
	path.addEllipse(0, 0, size, size);
	painter.setClipPath(path);

	const int x = (size - scaled.width()) / 2;
	const int y = (size - scaled.height()) / 2;
	painter.drawPixmap(x, y, scaled);
	return result;
}
} // namespace

ChatModel::ChatModel(QObject *parent) : QAbstractListModel(parent) {
}

int ChatModel::rowCount(const QModelIndex &parent) const {
	if (parent.isValid()) {
		return 0;
	}
	return m_entries.size();
}

QVariant ChatModel::data(const QModelIndex &index, int role) const {
	if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) {
		return QVariant();
	}

	const ChatEntry &entry = m_entries.at(index.row());
	switch (role) {
		case TypeRole:
			return static_cast< int >(entry.type);
		case SenderNameRole:
			return entry.senderName;
		case HtmlRole:
			return entry.html;
		case PlainRole:
			return entry.plain;
		case TimestampRole:
			return entry.timestamp;
		case SessionRole:
			return entry.session;
		case OwnMessageRole:
			return entry.ownMessage;
		case AvatarRole:
			return entry.avatar;
		case Qt::DisplayRole:
			return entry.plain;
		default:
			return QVariant();
	}
}

QHash< int, QByteArray > ChatModel::roleNames() const {
	QHash< int, QByteArray > names;
	names[TypeRole]        = "type";
	names[SenderNameRole]  = "senderName";
	names[HtmlRole]        = "html";
	names[PlainRole]       = "plain";
	names[TimestampRole]   = "timestamp";
	names[SessionRole]     = "session";
	names[OwnMessageRole]  = "ownMessage";
	names[AvatarRole]      = "avatar";
	return names;
}

void ChatModel::append(ChatEntry entry) {
	if (entry.timestamp.isNull()) {
		entry.timestamp = QDateTime::currentDateTime();
	}
	if (entry.plain.isEmpty() && !entry.html.isEmpty()) {
		entry.plain = htmlToPlain(entry.html);
	}
	if (entry.avatar.isNull() && entry.type != ChatEntry::Type::System) {
		entry.avatar = letterAvatar(entry.senderName, 36);
	}

	const int row = m_entries.size();
	beginInsertRows(QModelIndex(), row, row);
	m_entries.append(std::move(entry));
	endInsertRows();

	trimToLimit();
}

void ChatModel::clear() {
	if (m_entries.isEmpty()) {
		return;
	}
	beginResetModel();
	m_entries.clear();
	endResetModel();
}

QPixmap ChatModel::avatarFor(ClientUser *user, const QString &name) {
	if (user && !user->qbaTexture.isEmpty()) {
		QPixmap pixmap;
		if (pixmap.loadFromData(user->qbaTexture)) {
			return circularPixmap(pixmap, 36);
		}
	}
	return letterAvatar(name, 36);
}

QString ChatModel::htmlToPlain(const QString &html) {
	return QTextDocumentFragment::fromHtml(html).toPlainText();
}

void ChatModel::trimToLimit() {
	int limit = 2000;
	if (Global::get().s.iMaxLogBlocks > 0) {
		limit = Global::get().s.iMaxLogBlocks;
	}
	if (m_entries.size() <= limit) {
		return;
	}

	const int removeCount = m_entries.size() - limit;
	beginRemoveRows(QModelIndex(), 0, removeCount - 1);
	m_entries.erase(m_entries.begin(), m_entries.begin() + removeCount);
	endRemoveRows();
}

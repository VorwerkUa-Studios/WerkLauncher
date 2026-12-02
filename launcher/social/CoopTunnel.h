#pragma once

#include <QMap>
#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QWebSocket>

class SocialClient;

class CoopTunnelHost : public QObject {
  Q_OBJECT
public:
  explicit CoopTunnelHost(SocialClient *social, QObject *parent = nullptr);
  ~CoopTunnelHost() override;

  void start(quint16 localLanPort, const QString &instanceName,
             const QString &mcVersion, int maxPlayers = 8);
  void stop();

  bool isActive() const { return !m_roomId.isEmpty(); }
  QString roomId() const { return m_roomId; }
  quint16 lanPort() const { return m_lanPort; }
  int connectedGuests() const { return m_streams.size(); }

signals:
  void started(const QString &roomId);
  void stopped();
  void guestCountChanged(int count);
  void errorOccurred(const QString &error);

private slots:
  void onWsConnected();
  void onWsDisconnected();
  void onWsBinaryMessage(const QByteArray &frame);

private:
  void sendFrame(quint8 kind, quint32 streamId, const QByteArray &payload = {});
  void closeStream(quint32 streamId, bool notifyServer);

  SocialClient *m_social = nullptr;
  QWebSocket m_ws;
  QString m_roomId;
  QString m_instanceName;
  QString m_mcVersion;
  quint16 m_lanPort = 0;
  QMap<quint32, QTcpSocket *> m_streams;
};

class CoopTunnelClient : public QObject {
  Q_OBJECT
public:
  explicit CoopTunnelClient(SocialClient *social, QObject *parent = nullptr);
  ~CoopTunnelClient() override;

  bool start(const QString &roomId);
  void stop();

  bool isActive() const { return m_server.isListening(); }
  QString roomId() const { return m_roomId; }
  quint16 localPort() const { return m_server.serverPort(); }
  QString localAddress() const {
    return QString("127.0.0.1:%1").arg(m_server.serverPort());
  }

signals:
  void ready(const QString &localAddress);
  void stopped();
  void errorOccurred(const QString &error);

private slots:
  void onNewConnection();

private:
  SocialClient *m_social = nullptr;
  QTcpServer m_server;
  QString m_roomId;
};

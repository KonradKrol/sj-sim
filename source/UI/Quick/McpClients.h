#pragma once
#include <QtCore>

namespace LocalMcp {
namespace Clients {
inline QString command() { return QDir::toNativeSeparators(QCoreApplication::applicationFilePath()); }
inline QJsonObject entry() { return {{"command",command()},{"args",QJsonArray{"--mcp"}}}; }
inline QJsonObject config() { return {{"mcpServers",QJsonObject{{"sj-sim",entry()}}}}; }

inline QString claudeFolder()
{
#ifdef Q_OS_WIN
    const auto roaming=qEnvironmentVariable("APPDATA");
    if(roaming.isEmpty())return {};
    const auto standard=roaming+"/Claude";
    if(QFileInfo::exists(standard+"/claude_desktop_config.json"))return standard;
    const auto local=qEnvironmentVariable("LOCALAPPDATA");
    if(!local.isEmpty()){
        QDir packages(local+"/Packages");
        for(const auto &name:packages.entryList({"Claude_*"},QDir::Dirs)){
            const auto folder=packages.filePath(name+"/LocalCache/Roaming/Claude");
            if(QDir(folder).exists())return folder;
        }
    }
    return standard;
#elif defined(Q_OS_MACOS)
    return QDir::homePath()+"/Library/Application Support/Claude";
#else
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)+"/Claude";
#endif
}

inline QString codexFolder()
{
    return qEnvironmentVariable("CODEX_HOME",QDir::homePath()+"/.codex");
}

// Only add our own entry. Do not repair malformed files or replace an existing command.
enum Result { Missing, Invalid, Conflict, CannotWrite, Ready, Available };
inline Result configure(const QString &folder,bool codex,bool save)
{
    if(!QDir::isAbsolutePath(folder) || !QDir(folder).exists())return Missing;
    const auto file=QDir(folder).filePath(codex?"config.toml":"claude_desktop_config.json");
    QFile input(file);
    if(input.exists() && !input.open(QIODevice::ReadOnly))return Invalid;
    const auto old=input.isOpen()?input.readAll():QByteArray();
    if(input.error()!=QFile::NoError)return Invalid;
    input.close();
    QByteArray next;
    if(codex){
        // A JSON-quoted path is also a TOML basic string, including escaped Windows separators.
        const auto quoted=QJsonDocument(QJsonArray{command()}).toJson(QJsonDocument::Compact);
        const auto block=QByteArray("[mcp_servers.sj-sim]\ncommand = ")+quoted.mid(1,quoted.size()-2)+"\nargs = [\"--mcp\"]\n";
        const auto existing=QByteArray(old).replace("\r\n","\n");
        if(existing.contains(block))return Ready;
        if(existing.contains("sj-sim") && existing.contains("mcp_servers"))return Conflict;
        next=old+"\n"+block;
    }else{
        const auto doc=QJsonDocument::fromJson(old);
        if(!old.trimmed().isEmpty() && !doc.isObject())return Invalid;
        auto root=doc.object();
        if(root.contains("mcpServers") && !root.value("mcpServers").isObject())return Invalid;
        auto servers=root.value("mcpServers").toObject();
        if(servers.contains("sj-sim"))return servers.value("sj-sim").toObject()==entry()?Ready:Conflict;
        servers.insert("sj-sim",entry());
        root.insert("mcpServers",servers);
        next=QJsonDocument(root).toJson();
    }
    if(!save)return Available;
    if(!old.isEmpty() && !QFile::copy(file,file+".sj-sim-"+QUuid::createUuid().toString(QUuid::Id128)+".bak"))return CannotWrite;
    QSaveFile out(file);
    if(!out.open(QIODevice::WriteOnly) || out.write(next)!=next.size() || !out.commit())return CannotWrite;
    return Ready;
}
}
}

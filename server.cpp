#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <signal.h>
#include <sqlite3.h>
#include <string>
using namespace std;


sqlite3 *open_db()
{
    sqlite3 *db = NULL;

    sqlite3_open("social.db", &db);
    sqlite3_exec(db, "PRAGMA foreign_keys = ON;", NULL, NULL, NULL);

    const char *users_table =
        "CREATE TABLE IF NOT EXISTS users("
        "username TEXT PRIMARY KEY,"
        "password TEXT,"
        "type TEXT,"
        "privacy TEXT DEFAULT 'public'"
        ");";

    sqlite3_exec(db, users_table, 0, 0, 0);

    const char *posts_table =
        "CREATE TABLE IF NOT EXISTS posts ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "author TEXT,"
        "content TEXT,"
        "visibility TEXT DEFAULT 'public'" // public / friends / close_friends
        ");";

    sqlite3_exec(db, posts_table, 0, 0, 0);

    const char *friends_table =
        "CREATE TABLE IF NOT EXISTS friends ("
        "user TEXT,"
        "friend_user TEXT,"
        "type TEXT,"
        "PRIMARY KEY(user, friend_user),"
        "FOREIGN KEY(user) REFERENCES users(username),"
        "FOREIGN KEY(friend_user) REFERENCES users(username)"
        ");";
    sqlite3_exec(db, friends_table, 0, 0, 0);

    const char *private_messages_table =
        "CREATE TABLE IF NOT EXISTS private_messages ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "sender TEXT,"
        "recipient TEXT,"
        "content TEXT,"
        "timestamp DATETIME DEFAULT CURRENT_TIMESTAMP,"
        "FOREIGN KEY(sender) REFERENCES users(username),"
        "FOREIGN KEY(recipient) REFERENCES users(username)"
        ");";
    sqlite3_exec(db, private_messages_table, 0, 0, 0);

    const char *groups_table =
        "CREATE TABLE IF NOT EXISTS groups ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT UNIQUE"
        ");";
    sqlite3_exec(db, groups_table, 0, 0, 0);

    const char *group_members_table =
        "CREATE TABLE IF NOT EXISTS group_members ("
        "group_id INTEGER,"
        "username TEXT,"
        "PRIMARY KEY(group_id, username),"
        "FOREIGN KEY(group_id) REFERENCES groups(id),"
        "FOREIGN KEY(username) REFERENCES users(username)"
        ");";
    sqlite3_exec(db, group_members_table, 0, 0, 0);

    const char *group_messages_table =
        "CREATE TABLE IF NOT EXISTS group_messages ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "group_id INTEGER,"
        "sender TEXT,"
        "content TEXT,"
        "timestamp DATETIME DEFAULT CURRENT_TIMESTAMP,"
        "FOREIGN KEY(group_id) REFERENCES groups(id),"
        "FOREIGN KEY(sender) REFERENCES users(username)"
        ");";
    sqlite3_exec(db, group_messages_table, 0, 0, 0);

    return db;
}
// Înregistrează în DB
bool comanda_register(const char username[], const char password[], const char type[], sqlite3 *db)
{
    const char *sql = "INSERT INTO users (username, password, type) VALUES (?, ?, ?)";
    sqlite3_stmt *stmt;

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return false;

    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, password, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, type, -1, SQLITE_STATIC);

    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);

    sqlite3_finalize(stmt);
    return ok;
}
bool comanda_login(const char username[], const char password[], sqlite3 *db)
{
    const char *sql = "SELECT COUNT(*) FROM users WHERE username = ? AND password = ?";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return false;
    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, password, -1, SQLITE_STATIC);

    bool ok = false;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int count = sqlite3_column_int(stmt, 0);
        if (count == 1)
        {
            ok = true;
        }
    }

    sqlite3_finalize(stmt);
    return ok;
}

bool comanda_privacy(const char privacy[], const char username[], const char password[], sqlite3 *db)
{
    const char *sql = "UPDATE users SET privacy = ? WHERE username = ? AND password = ?";
    sqlite3_stmt *stmt;

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return false;

    sqlite3_bind_text(stmt, 1, privacy, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, password, -1, SQLITE_STATIC);

    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);

    sqlite3_finalize(stmt);
    return ok;
}
bool comanda_post(const char username[], const char post[], const char visibility[], sqlite3 *db)
{
    const char *sql = "INSERT INTO posts (author,content, visibility) VALUES (?, ?, ?)";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return false;

    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, post, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, visibility, -1, SQLITE_STATIC);

    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);

    sqlite3_finalize(stmt);
    return ok;
}
void comanda_list_posts(const char username[], bool logare, sqlite3 *db, char *raspuns)
{
    const char *sql;

    if (logare == false)
    {
        sql = "SELECT author, content FROM posts WHERE visibility='public';";
    }
    else
    {
        sql =
            "SELECT p.author, p.content "
            "FROM posts p "
            "LEFT JOIN friends f ON f.friend_user = ? AND f.user = p.author "
            "WHERE p.visibility='public' "
            "   OR (p.visibility='prieten' AND f.type IS NOT NULL) "
            "   OR (p.visibility='close_friends' AND f.type='apropiat');";
    }
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
    {
        exit(1);
    }
    if (logare)
        sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);

    int nr_columns = sqlite3_column_count(stmt);
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char *author = sqlite3_column_text(stmt, 0);
        const unsigned char *content = sqlite3_column_text(stmt, 1);
        strcat(raspuns, "Utilizatorul : ");
        strcat(raspuns, (const char *)author);
        strcat(raspuns, " a postat : ");
        strcat(raspuns, (const char *)content);
        strcat(raspuns, "\n");
    }

    sqlite3_finalize(stmt);
}
bool comanda_friend(const char username[], const char friend_name[], const char type_friend[], sqlite3 *db)
{
    const char *sql = "INSERT INTO friends (user,friend_user,type) VALUES (?, ?, ?)";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return false;

    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, friend_name, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, type_friend, -1, SQLITE_STATIC);

    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);

    sqlite3_finalize(stmt);
    return ok;
}
bool comanda_send_message(const char username[], const char friend_name[], const char message[], sqlite3 *db)
{
    const char *sql = "INSERT INTO private_messages (sender,recipient,content) VALUES (?, ?, ?)";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return false;

    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, friend_name, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, message, -1, SQLITE_STATIC);

    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);

    sqlite3_finalize(stmt);
    return ok;
}
void comanda_read_messages(const char username[], char *raspuns, sqlite3 *db)
{
    const char *sql =
        "SELECT sender, content, timestamp "
        "FROM private_messages WHERE recipient = ? "
        "ORDER BY timestamp ASC;";

    sqlite3_stmt *stmt;

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return;

    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char *sender = sqlite3_column_text(stmt, 0);
        const unsigned char *content = sqlite3_column_text(stmt, 1);
        const unsigned char *date = sqlite3_column_text(stmt, 2);

        strcat(raspuns, "Utilizatorul ");
        strcat(raspuns, (const char *)sender);
        strcat(raspuns, " ti-a trimis: ");
        strcat(raspuns, (const char *)content);
        strcat(raspuns, " la data ");
        strcat(raspuns, (const char *)date);
        strcat(raspuns, "\n");
    }

    sqlite3_finalize(stmt);
}
bool comanda_create_group(const char group_name[], const char members[][20], int members_count, sqlite3 *db)
{
    sqlite3_stmt *stmt;
    const char *sql = "INSERT INTO groups (name) VALUES (?)";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return false;

    sqlite3_bind_text(stmt, 1, group_name, -1, SQLITE_STATIC);
    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);

    if (!ok)
        return false;

    // Obținem id-ul grupului creat
    int group_id = (int)sqlite3_last_insert_rowid(db);

    // Adăugăm membrii în tabelul group_members
    sql = "INSERT INTO group_members (group_id, username) VALUES (?, ?)";
    for (int i = 0; i < members_count; i++)
    {
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
            return false;
        sqlite3_bind_int(stmt, 1, group_id);
        sqlite3_bind_text(stmt, 2, members[i], -1, SQLITE_STATIC);
        if (sqlite3_step(stmt) != SQLITE_DONE)
        {
            sqlite3_finalize(stmt);
            return false;
        }
        sqlite3_finalize(stmt);
    }

    return true;
}
bool comanda_send_group(const char sender[], const char group_name[], const char message[], sqlite3 *db)
{
    sqlite3_stmt *stmt;

    // aflăm id-ul grupului
    const char *sql = "SELECT id FROM groups WHERE name=?";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return false;
    sqlite3_bind_text(stmt, 1, group_name, -1, SQLITE_STATIC);

    int group_id = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        group_id = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);

    if (group_id == -1)
        return false; // grup inexistent

    // inserăm mesajul
    sql = "INSERT INTO group_messages (group_id, sender, content) VALUES (?, ?, ?)";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return false;
    sqlite3_bind_int(stmt, 1, group_id);
    sqlite3_bind_text(stmt, 2, sender, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, message, -1, SQLITE_STATIC);

    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return ok;
}
void comanda_read_group(const char username[], const char group_name[], char *raspuns, sqlite3 *db)
{
    sqlite3_stmt *stmt;

    const char *sql =
        "SELECT gm.sender, gm.content, gm.timestamp "
        "FROM group_messages gm "
        "JOIN groups g ON gm.group_id = g.id "
        "JOIN group_members m ON gm.group_id = m.group_id "
        "WHERE g.name=? AND m.username=? "
        "ORDER BY gm.timestamp ASC;";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, 0) != SQLITE_OK)
        return;

    sqlite3_bind_text(stmt, 1, group_name, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, username, -1, SQLITE_STATIC);

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char *sender = sqlite3_column_text(stmt, 0);
        const unsigned char *content = sqlite3_column_text(stmt, 1);
        const unsigned char *timestamp = sqlite3_column_text(stmt, 2);

        strcat(raspuns, (const char *)sender);
        strcat(raspuns, " a scris: ");
        strcat(raspuns, (const char *)content);
        strcat(raspuns, " la ");
        strcat(raspuns, (const char *)timestamp);
        strcat(raspuns, "\n");
    }

    sqlite3_finalize(stmt);
}

void handle_client(int client_sock)
{
    char buffer[1024];
    char username[20], password[20], type[20], privacy[20];
    bool logare = false;
    sqlite3 *db = open_db(); // deschidem DB o singură dată pentru proces

    while (1)
    {
        int bytes = recv(client_sock, buffer, sizeof(buffer) - 1, 0);
        if (bytes <= 0)
        {
            printf("Client disconnected.\n");
            close(client_sock);
            sqlite3_close(db);
            exit(0);
        }

        buffer[bytes] = '\0';

        // scoate \r\n
        buffer[strcspn(buffer, "\r\n")] = 0;

        // elimină spații la început
        char *cmd = buffer;
        while (*cmd == ' ')
            cmd++;

        // verifică dacă e comanda REGISTER
        if (strncmp(cmd, "REGISTER", 8) == 0)
        {
            if (sscanf(cmd, "REGISTER %19s %19s %19s", username, password, type) == 3)
            {
                if (comanda_register(username, password, type, db))
                {
                    send(client_sock, "Inregistrare reusita\n", 22, 0);
                    logare = true;
                }
                else
                    send(client_sock, "Intregistrare esuata!\n", 23, 0);
            }
            else
            {
                send(client_sock, "Formatul introdus nu este valid!\n", 34, 0);
            }
        }
        else if (strncmp(cmd, "LOGIN", 5) == 0)
        {
            if (sscanf(cmd, "LOGIN %19s %19s", username, password) == 2)
            {
                if (comanda_login(username, password, db))
                {
                    send(client_sock, "Logare reusita!\n", 16, 0);
                    logare = true;
                }
                else
                    send(client_sock, "Logare esuata!Trebuie sa va inregistrati!\n", 42, 0);
            }
            else
            {
                send(client_sock, "Formatul introdus nu este valid!\n", 34, 0);
            }
        }
        else if (strncmp(cmd, "CHANGE_PRIVACY", 14) == 0)
        {
            if (sscanf(cmd, "CHANGE_PRIVACY %19s", privacy) == 1)
            {
                if (comanda_privacy(privacy, username, password, db) && logare == true)
                {
                    send(client_sock, "Privacy setata cu succes", 24, 0);
                }
                else if (logare == false)
                {
                    send(client_sock, "Trebuie sa fiti logati!", 23, 0);
                }
            }
            else
            {
                send(client_sock, "Formatul introdus nu este valid!\n", 34, 0);
            }
        }
        else if (strcmp(cmd, "LOGOUT") == 0)
        {
            logare = false;
            username[0] = '\0', password[0] = '\0', type[0] = '\0', privacy[20] = '\0';
            send(client_sock, "V-ati deconectat!", 18, 0);
        }
        else if (strncmp(cmd, "POST", 4) == 0)
        {
            char visibility[10], post[500];
            if (sscanf(cmd, "POST %9s %[^\r\n]", visibility, post) == 2)
            {
                if (logare == true)
                {
                    if (comanda_post(username, post, visibility, db))
                        send(client_sock, "S-a postat!", 12, 0);
                    else
                        send(client_sock, "Nu s a putut posta!", 20, 0);
                }
                else
                {
                    send(client_sock, "Trebuie sa va logati mai intai!", 31, 0);
                }
            }
        }
        else if (strncmp(cmd, "LIST_POSTS", 10) == 0)
        {
            char raspuns[5000] = "";
            comanda_list_posts(username, logare, db, raspuns);
            send(client_sock, raspuns, strlen(raspuns), 0);
        }
        else if (strncmp(cmd, "ADD_FRIEND", 10) == 0)
        {
            if (logare == true)
            {
                char friend_name[20], type_friend[20];
                if (sscanf(cmd, "ADD_FRIEND %19s %19s", friend_name, type_friend))
                {
                    if (comanda_friend(username, friend_name, type_friend, db))
                    {

                        send(client_sock, "Ati adaugat un nou prieten!", 27, 0);
                    }
                    else
                    {
                        send(client_sock, "Nu exista acel utilizator sau l-ati adaugat deja!", 50, 0);
                    }
                }
            }
            else
            {
                send(client_sock, "Trebuie sa va logati mai intai!", 32, 0);
            }
        }
        else if (strncmp(cmd, "SEND_MESSAGE", 12) == 0)
        {
            if (logare == true)
            {
                char friend_name[20], message[1000];
                if (sscanf(cmd, "SEND_MESSAGE %19s %[^\r\n]", friend_name, message) == 2)
                {
                    if (comanda_send_message(username, friend_name, message, db))
                    {
                        send(client_sock, "Mesaj trimis cu succes!", 23, 0);
                    }
                }
            }
            else
            {
                send(client_sock, "Trebuie sa va logati mai intai!", 32, 0);
            }
        }
        else if (strncmp(cmd, "READ_MESSAGES", 13) == 0)
        {
            if (logare == true)
            {
                char raspuns[5000] = "";
                comanda_read_messages(username, raspuns, db);
                send(client_sock, raspuns, strlen(raspuns), 0);
            }
            else
            {
                send(client_sock, "Trebuie sa va logati mai intai!", 32, 0);
            }
        }
        else if (strncmp(cmd, "CREATE_GROUP", 12) == 0)
        {
            if (logare)
            {
                char group_name[50];
                char members[10][20]; // maxim 10 membri pentru exemplu
                int members_count = 0;

                char *token = strtok(cmd + 13, " ");
                if (token)
                {
                    strcpy(group_name, token);
                    while ((token = strtok(NULL, " ")) && members_count < 10)
                    {
                        strcpy(members[members_count++], token);
                    }

                    // adaugăm și creatorul grupului
                    strcpy(members[members_count++], username);

                    if (comanda_create_group(group_name, members, members_count, db))
                        send(client_sock, "Grup creat cu succes!\n", 23, 0);
                    else
                        send(client_sock, "Nu s-a putut crea grupul!\n", 28, 0);
                }
            }
            else
                send(client_sock, "Trebuie sa va logati mai intai!\n", 32, 0);
        }
        else if (strncmp(cmd, "SEND_GROUP", 10) == 0)
        {
            if (logare == true)
            {
                char group_name[50], message[1000];
                if (sscanf(cmd, "SEND_GROUP %49s %[^\r\n]", group_name, message) == 2)
                {
                    if (comanda_send_group(username, group_name, message, db))
                        send(client_sock, "Mesaj de grup trimis!", 23, 0);
                    else
                        send(client_sock, "Eroare la trimiterea mesajului!", 34, 0);
                }
                else
                {
                    send(client_sock, "Format invalid pentru SEND_GROUP!", 34, 0);
                }
            }
            else
            {
                send(client_sock, "Trebuie sa va logati mai intai!", 32, 0);
            }
        }
        else if (strncmp(cmd, "READ_GROUP", 10) == 0)
        {
            if (logare == true)
            {
                char group_name[50], raspuns[5000] = "";
                if (sscanf(cmd, "READ_GROUP %49s", group_name) == 1)
                {
                    comanda_read_group(username, group_name, raspuns, db);
                    send(client_sock, raspuns, strlen(raspuns), 0);
                }
                else
                {
                    send(client_sock, "Format invalid pentru READ_GROUP!", 34, 0);
                }
            }
            else
            {
                send(client_sock, "Trebuie sa va logati mai intai!", 32, 0);
            }
        }

        else
        {
            send(client_sock, "Comanda necunoscuta", 21, 0);
        }
    }
}

int main()
{
    int server_sock, client_sock;
    struct sockaddr_in server, client;
    socklen_t client_len = sizeof(client);

    signal(SIGCHLD, SIG_IGN);

    server_sock = socket(AF_INET, SOCK_STREAM, 0);

    server.sin_family = AF_INET;
    server.sin_port = htons(8080);
    server.sin_addr.s_addr = INADDR_ANY;

    bind(server_sock, (struct sockaddr *)&server, sizeof(server));
    listen(server_sock, 5);

    while (1)
    {
        client_sock = accept(server_sock, (struct sockaddr *)&client, &client_len);
        printf("Client conectat!\n");

        int pid = fork();
        if (pid == 0)
        {
            close(server_sock);
            handle_client(client_sock);
        }
        else
        {
            close(client_sock);
        }
    }

    return 0;
}

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
void print_menu() {
    printf("===== MENIU =====\n");
        printf("REGISTER <username> <password> <type> - Înregistrare\n");
        printf("LOGIN <username> <password> - Autentificare\n");
  
        printf("LOGOUT - Deconectare\n");
        printf("CHANGE_PRIVACY <public|private> - Setează privacy\n");
        printf("POST <public|prieten|close_friends> <mesaj> - Postează o știre\n");
        printf("LIST_POSTS - Listează postările vizibile\n");
        printf("ADD_FRIEND <username> <tip_prieten> - Adaugă prieten\n");
        printf("CREATE_GROUP <nume_grup> <membru1> <membru2> ... - Creează grup\n");
        printf("SEND_MESSAGE <username> <mesaj> - Trimite mesaj privat\n");
        printf("READ_MESSAGES - Citește mesajele primite\n");
    
    printf("=================\n");
}
int main() {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in server;

    server.sin_family = AF_INET;
    server.sin_port = htons(8080);
    inet_pton(AF_INET, "127.0.0.1", &server.sin_addr);

    connect(sock, (struct sockaddr*)&server, sizeof(server));

    char msg[1024], buffer[1024];
   print_menu();
    while (1) {
        printf("Comanda: ");
        fgets(msg, sizeof(msg), stdin);

        msg[strcspn(msg, "\n")] = 0; // elimină \n
        send(sock, msg, strlen(msg), 0);

        int bytes = recv(sock, buffer, sizeof(buffer)-1, 0);
        if (bytes <= 0) break;

        buffer[bytes] = '\0';
        printf("Server: %s\n", buffer);
    }

    close(sock);
    return 0;
}

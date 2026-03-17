#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/tcp.h>


#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>

#define TCP_PORT 2914 //bluetool tcp port.
#define BUF_SIZE 2048

void dumphex(const char * tag,const uint8_t * data, const int len)
{
    printf("%s", tag);
    for(int i = 0; i < len; i++)
    {
        printf("%02x ", data[i] & 0x0ff);

        if((i != 0 )&& ((i % 16) == 15))
        {
            printf("\n");
        }
    }
    printf("\r\n");
}

int main()
{
    int hci_sock, server_fd, client_fd;
    struct sockaddr_in addr;
    struct sockaddr_hci hci_addr;

    char buf[BUF_SIZE];

    /* -------- HCI RAW socket -------- */
    hci_sock = socket(AF_BLUETOOTH, SOCK_RAW, BTPROTO_HCI);

    if (hci_sock < 0) {
        perror("HCI socket");
        return 1;
    }

    memset(&hci_addr, 0, sizeof(hci_addr));
    hci_addr.hci_family = AF_BLUETOOTH;
    hci_addr.hci_dev = 0;          // hci0
    hci_addr.hci_channel = HCI_CHANNEL_RAW;

    if (bind(hci_sock, (struct sockaddr *)&hci_addr, sizeof(hci_addr)) < 0) {
        perror("HCI bind");
        return 1;
    }

    struct hci_filter flt;

    hci_filter_clear(&flt);
    hci_filter_all_ptypes(&flt);
    hci_filter_all_events(&flt);

    setsockopt(hci_sock, SOL_HCI, HCI_FILTER, &flt, sizeof(flt));

    printf("HCI RAW socket ready\n");

    /* -------- TCP Server -------- */
    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    addr.sin_family = AF_INET;
    addr.sin_port = htons(TCP_PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    bind(server_fd, (struct sockaddr*)&addr, sizeof(addr));
    listen(server_fd, 1);

    printf("TCP Server listening on %d\n", TCP_PORT);

    client_fd = accept(server_fd, NULL, NULL);

    printf("Client connected\n");

    /* disable Nagle */
    setsockopt(client_fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));

    /* -------- Forward loop -------- */

    while (1) {

        fd_set rfds;
        FD_ZERO(&rfds);

        FD_SET(hci_sock, &rfds);
        FD_SET(client_fd, &rfds);

        int maxfd = (hci_sock > client_fd ? hci_sock : client_fd) + 1;

        select(maxfd, &rfds, NULL, NULL, NULL);

        /* HCI -> TCP */
        if (FD_ISSET(hci_sock, &rfds)) {

            int len = read(hci_sock, buf, BUF_SIZE);

            if (len > 0) 
            {
                dumphex("HCI -> TCP: ", (uint8_t *)buf, len);
                send(client_fd, buf, len, 0);
            }
        }

        /* TCP -> HCI */
        if (FD_ISSET(client_fd, &rfds)) {

            int len = recv(client_fd, buf, BUF_SIZE, 0);
            if (len > 0) 
            {
                dumphex("TCP -> HCI: ", (uint8_t *)buf, len);
                write(hci_sock, buf, len);
            }
        }
    }

    close(client_fd);
    close(server_fd);
    close(hci_sock);

    return 0;
}
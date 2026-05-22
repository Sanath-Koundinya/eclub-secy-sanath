#include <stdio.h>
#include <stdint.h>
#include <string.h>
// Sanath Koundinya (With the use of ai for concept and to help when stuck on what functions to make, along with used it for packet format)
/*send_message()
↓
build_packet()
↓
send_raw()
↓
process_byte()
↓
CRC verify karo
↓
then extract packet
↓
handle_packet()
↓
send_ack()
notes for coding, please ignore.
*/

/*
PACKET FORMAT:
SYNC1 | SYNC2 | SEQ | TYPE | LEN | DATA | CRC |
SEQ  = sequence number
TYPE = DATA or ACK - Acknowledgement
LEN  = size
DATA = actual message
CRC  = checksum
*/

#define SYNC1 0xAA
#define SYNC2 0xAA

#define TYPE_DATA 1
#define TYPE_ACK  2

#define MAX_PAYLOAD 26 //32-6
#define MAX_PACKET_SIZE 32

typedef struct
{
    uint8_t seq;                     // packet number
    uint8_t type;                    // DATA or ACK
    uint8_t len;                     // payload size
    uint8_t data[MAX_PAYLOAD];       // actual payload

} Packet;


uint8_t transmit =0;
uint8_t last_recieve = 255;
/*
waiting_ack:
1 means sender is waiting for ACK
0 means sender is free
*/
uint8_t waiting_ack =0;
Packet lastly_transmitted;

/*
incoming stream buffer
*/
uint8_t recieve_buffer[128];

//for crc8 I used XOR as recommended by AI (code pasted from ai)
int recieve_count =0;
uint8_t crc8(uint8_t *data, int len)
{
    uint8_t crc =0;

    for(int i =0; i < len; i++)
    {
        crc ^= data[i];
    }

    return crc;
}


//own code
int build_packet(Packet *p, uint8_t *out){
    int idx =0;

    out[idx++] = SYNC1;
    out[idx++] = SYNC2;
    out[idx++] = p->seq;
    out[idx++] = p->type;
    out[idx++] = p->len;

    memcpy(&out[idx], p->data, p->len);
    idx += p->len;
    uint8_t crc = crc8(&out[2], 3 + p->len);
    out[idx++] = crc;

    return idx;
}

//own code
void send_raw(uint8_t *buf, int len){
    printf("transmit: ");

    for(int i =0; i < len; i++) {
        printf("%02X ", buf[i]); // hex coneversion
    }
    printf("\n");
}

//own code
void send_packet(Packet *p){
    uint8_t raw[MAX_PACKET_SIZE];
    int len = build_packet(p, raw);
    send_raw(raw, len);
}

//own code
void send_ack(uint8_t seq){
    Packet ack;
    ack.seq = seq;
    ack.type = TYPE_ACK;
    ack.len =0;
    send_packet(&ack);
}



void send_message(char *msg){
    Packet p;
    p.seq = transmit;
    p.type = TYPE_DATA;
    p.len = strlen(msg);
    memcpy(p.data, msg, p.len);

    lastly_transmitted = p; //for retransmission
    send_packet(&p);

    waiting_ack = 1;
}
//used partial ai help
void handle_packet(Packet *p){
    //own code
    if(p->type == TYPE_ACK){
        if(waiting_ack && p->seq == transmit){
            printf("ACK RECEIVED %d\n",p->seq);
            waiting_ack =0;
            transmit++;
        }
        return;
    }
//partial ai help
   if(p->seq == last_recieve){
        printf("DUPLICATE PACKET IGNORED\n");
        send_ack(p->seq); //resending ack
        return;
    }


    last_recieve = p->seq;
    printf("MESSAGE RECEIVED: ");

    for(int i =0; i < p->len; i++)
    {
        printf("%c", p->data[i]);
    }

    printf("\n");
    send_ack(p->seq);
}

//now reciever
void process_byte(uint8_t b)
{
    recieve_buffer[recieve_count++] = b;
    while(recieve_count >= 6) //min is 2+1+1+1+1 (as in length of data inside the packet is 1)
    {
//ai code, didn't know memmove was a function (was stuck here)
        if(recieve_buffer[0] != SYNC1 || recieve_buffer[1] != SYNC2)
        {
            memmove(recieve_buffer,recieve_buffer + 1,--recieve_count); //shift buffer by 1
            continue;
        }
        uint8_t len = recieve_buffer[4];


        int total =6+len;
         if(recieve_count < total)  return;

        //to verify crc, own code
        uint8_t computed_crc =crc8(&recieve_buffer[2],3 + len);
        uint8_t received_crc =recieve_buffer[total - 1];

        if(computed_crc != received_crc){
            printf("CRC ERROR\n");
            memmove(recieve_buffer, recieve_buffer + 1, --recieve_count);

            continue;
        }

    //now reciever has gotten the preoper packet, we need to retaxonomify
        Packet p;

        p.seq  = recieve_buffer[2];
        p.type = recieve_buffer[3];
        p.len  = recieve_buffer[4];

        memcpy(p.data,&recieve_buffer[5],p.len);

        handle_packet(&p);

        memmove(recieve_buffer, recieve_buffer + total,recieve_count - total);
        recieve_count -= total;
    }
}
//own code
void retransmit(){
    if(waiting_ack){
        printf("TIMEOUT --> RETRANSMIT \n");
        send_packet(&lastly_transmitted);
    }
}
//ai code below
int main()
{
    send_message("HELLO");
    //test case as the actual demonstration

    uint8_t demo_stream[] =
    {
        0x91,
        0x82,

        0xAA,
        0xAA,

        0x00,
        0x01,
        0x05,

        'H',
        'E',
        'L',
        'L',
        'O',

        0x47
    };

    int size =sizeof(demo_stream);

    for(int i =0; i < size; i++)
    {
        process_byte(demo_stream[i]);
    }

    retransmit();

    return 0;
}
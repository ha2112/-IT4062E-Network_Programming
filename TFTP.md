# Trivial File Transfer Protocol (TFTP) Summary

**Full name:** Trịnh Hồng Anh
**Student ID:** 20235896

---

## I. Overview

- Any transfer begins with a request to read or write a file, which also serves to request a connection. If the server grants the request, the connection is opened and the file is sent in fixed length blocks of 512 bytes.

- Each data packet contains one block of data and must be acknowledged by an acknowledgment packet before the next packet can be sent. A data packet of less than 512 bytes signals termination of a transfer.

- If a packet gets lost in the network, the intended recipient will timeout and may retransmit his last packet (which may be data or an acknowledgment), thus causing the sender of the lost packet to retransmit that lost packet. The sender must keep just one packet on hand for retransmission, since the lock step acknowledgment guarantees that all older packets have been received.

- Errors are caused by 3 types of events:

  - Not being able to satisfy the requests (e.g., file not found, access violation, user not found).
  - Receiving a packet which cannot be explained by a delay or duplication in the network (e.g., an incorrectly formed packet).
  - Losing access to necessary resources (e.g., disk full, access denied during transfer).

- TFTP recognizes only one error condition that does not cause termination, the source port of a received packet being incorrect. In this case, an error packet is sent to the originating host.

## II. Command Sequences

### 1. For a Read Request (RRQ)

1. The client sends an RRQ packet to the server.
2. The server sends back DATA packets, starting with block number 1.
3. The client sends an ACK packet with the corresponding block number for each DATA packet it receives.
4. The server will send the next DATA packet only after receiving the ACK for the previous one.

### 2. For a Write Request (WRQ)

1. The client sends a WRQ packet to the server.
2. The server responds with an ACK packet with block number 0.
3. The client then sends the first DATA packet with block number 1.
4. The server sends an ACK with the corresponding block number for each DATA packet. The client will only send the next DATA packet after receiving the ACK for the previous one.

**Notice:** Termination of the transfer is signaled by a DATA packet containing less than 512 bytes of data. A DATA packet with exactly 0 bytes also terminates the transfer. This final DATA packet must also be acknowledged.

## III. Packets Format

All TFTP packets begin with a 2-byte opcode that indicates the packet type. The structure of the rest of the packet depends on this opcode.

There are five types of TFTP packets:

- **Read Request (RRQ)** - Opcode 1
- **Write Request (WRQ)** - Opcode 2
- **Data (DATA)** - Opcode 3
- **Acknowledgment (ACK)** - Opcode 4
- **Error (ERROR)** - Opcode 5

### 1. RRQ/WRQ

**Structure:**

```
2 bytes    string   1 byte   string   1 byte
-------------------------------------------------------
| Opcode | Filename |   0   |  Mode   |   0   |
-------------------------------------------------------
```

**Key components:**

- **Opcode:** 1 for RRQ, 2 for WRQ.
- **Filename:** A sequence of bytes in netascii, terminated by a null byte (0).
- **Mode:** A string indicating the transfer mode, such as "netascii" or "octet", also terminated by a null byte.

### 2. DATA

**Structure:**

```
2 bytes   2 bytes      n bytes
---------------------------------------
| Opcode | Block # |     Data        |
---------------------------------------
```

**Key components:**

- **Opcode:** 3.
- **Block #:** A 16-bit number representing the block of data. It starts at 1 and is incremented for each subsequent data packet.
- **Data:** Contains between 0 and 512 bytes of the file being transferred.

### 3. ACK

**Structure:**

```
2 bytes   2 bytes
-------------------------
| Opcode | Block # |
-------------------------
```

**Key Components:**

- **Opcode:** 4.
- **Block #:** The 16-bit block number of the DATA packet being acknowledged. For a WRQ, the initial ACK from the server has a block number of 0.

### 4. ERROR

**Structure:**

```
2 bytes   2 bytes      string    1 byte
---------------------------------------------
| Opcode | ErrorCode |  ErrMsg  |   0   |
---------------------------------------------
```

**Key components:**

- **Opcode:** 5.
- **ErrorCode:** A 16-bit number indicating the nature of the error (e.g., 1 for "File not found").
- **ErrMsg:** A human-readable error message in netascii, terminated by a null byte.

**Error Codes:**

| Value | Meaning                                  |
| ----- | ---------------------------------------- |
| 0     | Not defined, see error message (if any). |
| 1     | File not found.                          |
| 2     | Access violation.                        |
| 3     | Disk full or allocation exceeded.        |
| 4     | Illegal TFTP operation.                  |
| 5     | Unknown transfer ID.                     |
| 6     | File already exists.                     |
| 7     | No such user.                            |

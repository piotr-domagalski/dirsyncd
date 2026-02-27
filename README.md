# a simple directory synchronisation daemon
in c, for a uni project. runs on linux

I shouldn't have to say this, but under no circumstances let it touch a publicly exposed port;
security wasn't high on the list of priorities, and if it were: this is still baby's first c networking.

## dependencies
- libcyaml - for config parsing
- openssl - for file hashing

## compiling
just `make` (works on my machine (tm))

## usage
`./dirsyncd <path to config>`

the program detects whether to run as server or client depending on the passed config (inspired by openvpn).
see examples/ for sample configs - many of the options are unimplemented though, see limitations.

all paths in the config are relative to current working dir, not the config itself.

## about
### client
Single threaded, with a main loop which:
1. sends all file events it detected
2. recvs and responds to server messages

### server
Single threaded, runs a `select()`-based main loop with a finite state machine for each client.
Upon connecting, a client is placed in the `CS_AWAIT_HELLO` state. After receiving a hello message (see protocol)
it moves to `CS_RECV_CHANGES`, which is the default and allows a client to send file change events.

Once an event is received, the sender is sent an upload request and moved to the `CS_AWAIT_UL_ACK` state,
while all other clients are sent download requests and moved to `CS_AWAIT_DL_ACK`.

All change messages are discarded (TODO: queued) until an ack is received.
The clients are then moved to the `CS_UPLOADING`/`CS_DOWNLOADING` states.
The sender (in `CS_UPLOADING`) sends a series of data messages containing the requested file's contents,
followed by a fin, which are then saved to a file on the server and broadcast to all other clients.

### notable structs and functions
#### dirwatcher.h
`dirwatcher_t` wraps inotify, providing a simple api consisting of
- `dirwatcher_add_dir()` - recursively adds inotify watches on all subdirectories of the given dir
- `dirwatcher_next_event()` - reads inotify events and skips them until a change is encountered

#### hashmap.h
dirwatcher stores file states (path, content hash, attributes) in a `hashmap_t` of `file_info_t`s,
and compares them with an inotify event to decide if it should be ignored or emitted to a client's main loop.
This is also where `hash_file_contents()` lives.

#### proto.h
the protocol implementation, in `*_message_t` structs, their respective `*_create()` initialisers, and `serialise/deserialise_message()`.

`proto_socket_t` wraps POSIX sockets while taking care of partial reads, exposes
`proto_socket_write_message()`, `proto_socket_read_message()` - for sending and receiving protocol messages,
with serialisation of basic data types in `serialisation.h`, and more complex structs in their respective .h/.c files

#### client.h
`client_main()` and helpers

#### server.h
`server_main()`, helpers, and the state machine implementation (`client_state_t`, `client_info_t`)

### example communication:
```
client1: connects, sends hello
client2: connects, sends hello
server: accepts connections, receives hellos

c1: file foobar changed
server to c1: upload request
server to c2: download request

<had either client sent more change messages, they would've been ignored - TODO: message queue>

c1, c2: acks
c1: data1
server: writes data1 to file, sends it to c2
c1: data2
server: writes data2 to file, sends it to c2
...
c1: fin
server: sends fin to c2

server can now accept further changes from either client
...
```

## limitations
1. doesn't handle simultaneous modifications
2. watches directories recursively, but doesn't create them at runtime
3. no permissions or ssl certs

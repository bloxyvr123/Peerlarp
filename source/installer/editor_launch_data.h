// Explicit, one-use request carried by the SDK title-launch API.
typedef struct PeerSlopEditorLaunchData {
    DWORD magic,version,returnToDashLaunch,guard;
} PeerSlopEditorLaunchData;
#define PEERSLOP_EDITOR_LAUNCH_MAGIC 0x50534544
#define PEERSLOP_EDITOR_LAUNCH_GUARD 0xafacbabb

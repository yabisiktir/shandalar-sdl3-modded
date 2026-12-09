/* ManaLink (network play) interface used by the Magic.exe shell. The port has
 * no ManaLink: magic_shell_port.c answers "not running, no opponent". */
#ifndef SHANDALAR_MAGIC_SHELL_MANALINKINTERFACE_H
#define SHANDALAR_MAGIC_SHELL_MANALINKINTERFACE_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

BOOL InitFamInterfaceGpd(void);
BOOL CloseFamInterfaceGpd(void);
int FamInterface_Flush(void);
int FamInterface_SendPacket(void *packet_header, unsigned int packet_kind);
int FamInterface_ReceivePacket(unsigned int packet_kind, void *packet_storage);
int FamInterface_WaitForOpponent(unsigned int wait_kind);
int FamInterface_Taunt(void);
int FamInterface_SetDuelVersion(unsigned char major_version, unsigned char minor_version);
int FamInterface_SetDuelState(int duel_state);
int FamInterface_GetDuelState(unsigned int *out_duel_state);
int FamInterface_PostDuelResult(unsigned int duel_result);
BOOL FamInterface_UpdateScreenName(void);
BOOL FamInterface_EndSession(void);
BOOL FamInterface_GoneToMovies(void);
unsigned int FamInterface_IsManaLinkRunning(void);
unsigned int FamInterface_IsNetworkAlive(void);
unsigned int FamInterface_IsNetworkTEN(void);
unsigned int FamInterface_IsHost(void);
int FamInterface_HasOpponent(void);
int FamInterface_SendFile(unsigned int file_kind, char *filename);

#ifdef __cplusplus
}
#endif

#endif

#ifndef ZW_MODNET_H
#define ZW_MODNET_H
#include <stdint.h>
#include <stddef.h>
/* Native file-layer APIs. Buffers belong to the caller and are freed with free(). */
void PortZw_NetPolicy(int balanced);
int PortZw_NetBalanced(void);
int PortZw_NetExport(uint8_t **bytes,uint32_t *size,char *why,size_t whySize);
int PortZw_NetPrepare(const uint8_t *const *bundles,const uint32_t *sizes,int peers,char *why,size_t whySize);
/* At most one character built per call. 0 pending, 1 committed, -1 failed. */
int PortZw_NetBuildStep(char *why,size_t whySize);
int PortZw_NetRemaining(void);
int PortZw_NetActive(void);
int PortZw_NetBusy(void);
int PortZw_NetCatalog(uint8_t **bytes,uint32_t *size);
void PortZw_NetRestore(void);
#endif

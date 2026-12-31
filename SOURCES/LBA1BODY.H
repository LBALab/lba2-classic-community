#ifndef LBA1BODY_H
#define LBA1BODY_H

#include <OBJECT/AFF_OBJ.H>
#include <SYSTEM/ADELINE_TYPES.H>

/* LBA1's bodies, for the engine's renderer.

   LBA1 stores a body its own way (docs/ENGINE_FILE_FORMATS.md, "LBA1 body"): 16-bit counts with
   each section right behind the last, no table of offsets, polygons of any number of corners, a
   normal per corner. ObjectDisplay reads an LBA2 body: a table of offsets, triangles and
   quadrilaterals in runs of one type, a normal per point. The loader builds the second from the
   first, in memory; the file on disk is only read. */

/* Room for any body the loader accepts: the header, then every section as full as ObjectDisplay
   takes it (the limits are AFF_OBJ.H's). A polygon can cost a run header of 8 bytes besides its
   12, a line or a sphere takes 8, and at most one normal of a face goes with each polygon. */
#define LBA1_BODY_MAX_SIZE \
    ((S32)sizeof(T_BODY_HEADER) + MAX_NB_GROUPES * 8 + MAX_NB_POINTS * 16 + MAX_NB_POLYS * 28)

/* Builds the LBA2 body of the LBA1 body in \p src, \p srcSize bytes as they are in the HQR, into
   \p dst, which holds \p dstMax bytes and is aligned for an S32.

   Returns the size of what was built. Returns 0 and points \p why at a reason, in English, for a
   body it refuses: one cut short, one that names a point, a normal or a group that isn't there,
   one larger than ObjectDisplay holds. Nothing outside \p src is read and nothing outside \p dst
   is written, whatever \p src holds. */
S32 Lba1_LoadBody(const U8 *src, S32 srcSize, U8 *dst, S32 dstMax, const char **why);

#endif /* LBA1BODY_H */

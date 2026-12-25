#include "FOLLOWCAM_COVER.H"

#include "3DEXT/LBA_EXT.H" /* T_DECORS */
#include "3DEXT/VAR_EXT.H" /* the camera, the scenery and its bodies */

#include <OBJECT/AFF_OBJ.H>
#include <SYSTEM/HQRRESS.H>

#include <math.h>

/* See FOLLOWCAM_COVER.H. */

#define UNITS (4096.0 / (2.0 * 3.14159265358979323846)) /* angles are 4096 to the turn */

/* Marks what one piece of scenery covers, by the polygons it is drawn with. */
static void cover_piece(T_COVER *g, const T_DECORS *dec, const T_COVER_VEC *origin) {
    const double turn = (dec->Beta & 0xFFFF) / UNITS;
    const double cosT = cos(turn), sinT = sin(turn);
    const U8 *body = (const U8 *)HQR_Get(HQR_Isle_Obj, dec->Body & 0xFFFF);
    const T_BODY_HEADER *header = (const T_BODY_HEADER *)body;
    const T_OBJ_POINT *points = (const T_OBJ_POINT *)(body + header->OffPoints);
    const U8 *poly = body + header->OffPolys;
    const U8 *end = body + header->OffLines;

    /* Blocks of polygons of one type, each headed by the type, how many there
     * are and a U32. A polygon starts with its three or four points. */
    while (poly < end) {
        const U16 type = ((const U16 *)poly)[0];
        const S32 size = ObjectPolySize(type);
        const S32 corners = (type & (1 << 15)) ? 4 : 3;
        S32 left = ((const U16 *)poly)[1];

        for (poly += 8; left > 0; left--, poly += size) {
            T_COVER_VEC p[4];
            S32 i;

            for (i = 0; i < corners; i++) {
                const T_OBJ_POINT *pt = &points[((const U16 *)poly)[i]];

                p[i].X = origin->X + pt->X * cosT + pt->Z * sinT;
                p[i].Y = origin->Y + pt->Y;
                p[i].Z = origin->Z + pt->Z * cosT - pt->X * sinT;
            }
            FollowCamCoverPolygon(g, p, corners);
        }
    }
}

S32 FollowCamSceneryCover(S32 x, S32 y, S32 z, S32 half, S32 tall, S32 alpha) {
    const double cosB = cos(BetaCam / UNITS), sinB = sin(BetaCam / UNITS);
    const double back = VueDistance * cos(alpha / UNITS);
    const double eyeX = VueOffsetX - back * sinB;
    const double eyeY = VueOffsetY + VueDistance * sin(alpha / UNITS);
    const double eyeZ = VueOffsetZ + back * cosB;
    T_COVER g;
    T_COVER_VEC feet;
    S32 i, k;

    feet.X = x - eyeX;
    feet.Y = y - eyeY;
    feet.Z = z - eyeZ;
    FollowCamCoverStart(&g, &feet, cosB, sinB, half, tall);

    for (i = 0; i < NbObjDecors; i++) {
        const T_DECORS *dec = &ListDecors[i];
        T_COVER_VEC box[8], origin;

        if (dec->Body & DEC_INVISIBLE)
            continue;
        for (k = 0; k < 8; k++) {
            box[k].X = ((k & 1) ? dec->XMax : dec->XMin) - eyeX;
            box[k].Y = ((k & 2) ? dec->YMax : dec->YMin) - eyeY;
            box[k].Z = ((k & 4) ? dec->ZMax : dec->ZMin) - eyeZ;
        }
        if (FollowCamCoverMisses(&g, box, 8))
            continue; /* most scenery ends here */

        origin.X = dec->Xworld - eyeX;
        origin.Y = dec->Yworld - eyeY;
        origin.Z = dec->Zworld - eyeZ;
        cover_piece(&g, dec, &origin);
    }

    return FollowCamCoverMost(&g);
}

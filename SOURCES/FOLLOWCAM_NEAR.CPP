#include "FOLLOWCAM_NEAR.H"

#include "3DEXT/LBA_EXT.H" /* T_DECORS */
#include "3DEXT/VAR_EXT.H" /* the camera, the scenery and its bodies */
#include "COMMON.H"        /* CLIP_NEAR */
#include "EXTFOV.H"
#include "FOLLOWCAM_CFG.H"

#include <OBJECT/AFF_OBJ.H>
#include <SVGA/SCREEN.H> /* ModeDesiredX, ModeDesiredY */
#include <SYSTEM/HQRRESS.H>

/* See FOLLOWCAM_NEAR.H. */

/* A point of the scene from the look-at point. */
static void near_corner(T_NEAR_CORNER *c, S32 x, S32 y, S32 z, double cosB, double sinB) {
    x -= VueOffsetX;
    z -= VueOffsetZ;
    c->Back = z * cosB - x * sinB;
    c->Up = y - VueOffsetY;
    c->Across = x * cosB + z * sinB;
}

/* The pitch, no lower than `alpha`, that shows one piece of scenery whole. By the
 * polygons it is drawn with: the box round a gable or an arch is much larger than
 * what is there. `gone` is that its origin is past the clip. */
static S32 near_piece_whole(const T_DECORS *dec, const T_NEAR_VIEW *v, const T_NEAR_CORNER *origin, S32 gone, S32 alpha) {
    const double turn = ((dec->Beta & 0xFFFF) + BetaCam) / FOLLOW_CAM_NEAR_UNITS;
    const double cosT = cos(turn), sinT = sin(turn);
    const U8 *body = (const U8 *)HQR_Get(HQR_Isle_Obj, dec->Body & 0xFFFF);
    const T_BODY_HEADER *header = (const T_BODY_HEADER *)body;
    const T_OBJ_POINT *points = (const T_OBJ_POINT *)(body + header->OffPoints);
    const U8 *poly = body + header->OffPolys;
    const U8 *end = body + header->OffLines;
    double missing = 0;
    S32 whole = gone ? FollowCamNearClearPitch(v, origin) : alpha;

    /* Blocks of polygons of one type, each headed by the type, how many there
     * are and a U32. A polygon starts with its three or four points. */
    while (poly < end) {
        const U16 type = ((const U16 *)poly)[0];
        const S32 size = ObjectPolySize(type);
        const S32 corners = (type & (1 << 15)) ? 4 : 3;
        S32 left = ((const U16 *)poly)[1];

        for (poly += 8; left > 0; left--, poly += size) {
            T_NEAR_CORNER c[4];
            double share;
            S32 i;

            for (i = 0; i < corners; i++) {
                const T_OBJ_POINT *pt = &points[((const U16 *)poly)[i]];

                c[i].Back = origin->Back + pt->Z * cosT - pt->X * sinT;
                c[i].Up = origin->Up + pt->Y;
                c[i].Across = origin->Across + pt->X * cosT + pt->Z * sinT;
            }
            share = FollowCamNearMissing(v, c, corners, gone);
            if (share == 0)
                continue;
            missing += share;
            for (i = 0; i < corners; i++) {
                if (FollowCamNearDepth(v, &c[i]) < v->Clip) {
                    const S32 clear = FollowCamNearClearPitch(v, &c[i]);

                    if (clear > whole)
                        whole = clear;
                }
            }
        }
    }

    return missing > FOLLOW_CAM_NEAR_SHARE ? whole : alpha;
}

S32 FollowCamWholePitch(S32 alpha) {
    const double cosB = cos(BetaCam / FOLLOW_CAM_NEAR_UNITS), sinB = sin(BetaCam / FOLLOW_CAM_NEAR_UNITS);
    T_NEAR_VIEW v;
    S32 pitch = alpha;
    S32 whole, i;

    v.Dist = VueDistance;
    v.Clip = ExtFov_NearClipNow(CLIP_NEAR) + FOLLOW_CAM_NEAR_MARGIN;
    v.EdgeX = ModeDesiredX * 0.5 / ExtFov_FocalNow(ChampX);
    v.EdgeY = ModeDesiredY * 0.5 / ExtFov_FocalNow(ChampZ);
    FollowCamNearTilt(&v, pitch);

    /* Looking down over one piece may bring the clip to another, so round and
     * round until a whole turn has found none. */
    for (i = 0, whole = 0; whole < NbObjDecors; i = (i + 1) % NbObjDecors, whole++) {
        const T_DECORS *dec = &ListDecors[i];
        T_NEAR_CORNER origin, box[8];
        S32 gone, need, k;

        if (dec->Body & DEC_INVISIBLE)
            continue;

        /* Most scenery ends here, with its box. The origin can be outside it. */
        near_corner(&origin, dec->Xworld, dec->Yworld, dec->Zworld, cosB, sinB);
        gone = FollowCamNearDepth(&v, &origin) < v.Clip;
        for (k = 0; k < 8; k++)
            near_corner(&box[k], (k & 1) ? dec->XMax : dec->XMin, (k & 2) ? dec->YMax : dec->YMin,
                        (k & 4) ? dec->ZMax : dec->ZMin, cosB, sinB);
        if (FollowCamNearUntouched(&v, box, 8, gone))
            continue;

        need = near_piece_whole(dec, &v, &origin, gone, pitch);
        if (need > pitch) {
            if (need > FOLLOW_CAM_ALPHA_MAX)
                return alpha;
            pitch = need;
            FollowCamNearTilt(&v, pitch);
            whole = -1;
        }
    }

    return pitch;
}

#ifndef U3_VERE_MARS_H
#define U3_VERE_MARS_H

#include "types.h"
#include "vere.h"

  /** Data types.
  **/
    /* u3_gift: mars pending reponse.
    */
      typedef struct _u3_gift {
        struct _u3_gift* nex_u;           //  next response
        c3_d             len_d;           //  length
        c3_y*            hun_y;           //  bytes
        c3_d             tim_d;           //  when queued (effects), ns
        enum {                            //  type
          u3_gift_fact_e = 0,             //    effects
          u3_gift_rest_e = 1              //    any
        } sat_e;                          //
        union {                           //  data
          c3_d           eve_d;           //    event number
          void*          ptr_v;           //    any
        };
      } u3_gift;

    /* u3_mars: the urbit state machine.
    */
      typedef struct _u3_mars {
        c3_d    key_d[4];                 //  disk key
        c3_c*   dir_c;                    //  execution directory (pier)
        c3_d    sen_d;                    //  last event requested
        c3_d    dun_d;                    //  last event processed
        c3_h    mug_h;                    //  hash of state
        c3_h    mas_w;                    //  memory threshold state
        c3_h    fag_w;                    //  flags
        u3_noun sac;                      //  space measurement
        u3_disk* log_u;                   //  event log
        u3_meta met_u;                    //  metadata
        struct {                          //  snapshot
          c3_d       eve_d;               //    last saved
          c3_d       use_d;               //    microseconds of events since
          c3_d       tak_d;               //    tasks since dirty pages were checked
        } sav_u;                          //
        u3_moat*     inn_u;               //  input stream
        u3_mojo*     out_u;               //  output stream
        u3_cue_xeno* sil_u;               //  cue handle
        enum {                            //  state
          u3_mars_work_e = 0,             //    working
          u3_mars_save_e = 1,             //    snapshotting
          u3_mars_exit_e = 2,             //    exiting
          u3_mars_pack_e = 3,             //    packing, then snapshotting
          u3_mars_meld_e = 4              //    melding, then snapshotting
        } sat_e;                          //
        c3_w    liv_w;                    //  pack or meld options (u3_melt_*)
        const c3_c* liv_c;                //  why: "live" or "memory"
        struct {                          //  response queue
          u3_gift* ent_u;                 //    entry
          u3_gift* ext_u;                 //    exit
        } gif_u;                          //
        void  (*xit_f)(void);             //  exit callback
      } u3_mars;

  /** Functions.
  **/
    /* u3_mars_make(): construct a pier.
    */
      void
      u3_mars_make(u3_mars* mar_u);

    /* u3_mars_boot(): boot a new ship.
    */
      c3_o
      u3_mars_boot(void* ram_u, c3_d len_d, c3_y* hun_y);

    /* u3_mars_load(): load pier.
    */
      void
      u3_mars_load(u3_mars* mar_u, u3_disk_load_e lod_e);

    /* u3_mars_work(): init mars
    */
      void
      u3_mars_work(u3_mars* mar_u);

    /* u3_mars_kick(): try to send a task into mars.
    */
      c3_o
      u3_mars_kick(void* ram_u, c3_d len_d, c3_y* hun_y);

    /* u3_mars_grab(): garbage collect.
    */
      u3_noun
      u3_mars_grab(c3_o pri_o);

    /* u3_mars_play(): replay up to [eve_d], snapshot every [sap_d].
    */
      c3_d
      u3_mars_play(u3_mars* mar_u, c3_d eve_d, c3_d sap_d);

#endif /* ifndef U3_VERE_MARS_H */

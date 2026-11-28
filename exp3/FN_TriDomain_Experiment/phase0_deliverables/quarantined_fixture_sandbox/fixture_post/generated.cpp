#include <cstdint>
#include <algorithm>

namespace {
inline __int128 fn_ediv(__int128 a, __int128 b) { if(b==0) return 0; __int128 q=a/b,r=a%b; if(r!=0&&((r<0)!=(b<0))) q+=(b>0?-1:1); if(a-q*b<0) q+=(b>0?-1:1); return q; }
inline __int128 fn_emod(__int128 a, __int128 b) { return (b==0)?0:(a-b*fn_ediv(a,b)); }
inline __int128 arr_get(const int64_t* a,int32_t n,__int128 i){ return (!a||i<0||i>=n)?0:(__int128)a[i]; }
} // namespace

extern "C" {
int64_t fn_organ_0(const int64_t* p,const int64_t* arr,int32_t arr_len,int32_t* st_out){
  __int128 v[16]{}; for(int i=0;i<4;++i) v[i]=p?p[i]:0;
  __int128 res=((v[0])+(1LL)); if(st_out)*st_out=0; return (int64_t)res;
}
int64_t fn_organ_1(const int64_t* p,const int64_t* arr,int32_t arr_len,int32_t* st_out){
  __int128 v[16]{}; for(int i=0;i<4;++i) v[i]=p?p[i]:0;
  __int128 res=((v[0])+(1LL)); if(st_out)*st_out=0; return (int64_t)res;
}
int64_t fn_organ_2(const int64_t* p,const int64_t* arr,int32_t arr_len,int32_t* st_out){
  __int128 v[16]{}; for(int i=0;i<4;++i) v[i]=p?p[i]:0;
  __int128 res=((v[0])+(1LL)); if(st_out)*st_out=0; return (int64_t)res;
}
int64_t fn_eval_organ(uint32_t oid,const int64_t* p,const int64_t* arr,int32_t arr_len,int32_t* st_out){
  switch(oid){
    case 0: return fn_organ_0(p,arr,arr_len,st_out);
    case 1: return fn_organ_1(p,arr,arr_len,st_out);
    case 2: return fn_organ_2(p,arr,arr_len,st_out);
    default: if(st_out)*st_out=4; return 0;
  }
}
int64_t fn_eval_task(uint32_t tid,const int64_t* p,const int64_t* arr,int32_t arr_len,int32_t* st_out){
  switch(tid){
    case 0: return fn_organ_2(p,arr,arr_len,st_out);
    default: if(st_out)*st_out=4; return 0;
  }
}
}

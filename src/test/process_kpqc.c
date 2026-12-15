#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/params.h>
#include <openssl/provider.h>
#include <openssl/rand.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define PROP "provider=autobricks-kpqc"
static const unsigned char msg[] = "Autobricks KpqC process test";

struct state { OSSL_LIB_CTX *ctx; OSSL_PROVIDER *def; OSSL_PROVIDER *kpqc; };

static int io(int fd, void *p, size_t n, int writing) {
    unsigned char *b = p;
    while (n) { ssize_t r = writing ? write(fd, b, n) : read(fd, b, n);
        if (r <= 0) return 0;
        b += (size_t)r;
        n -= (size_t)r;
    }
    return 1;
}
static int send_blob(int fd, const unsigned char *p, size_t n) {
    uint64_t s = n; return io(fd, &s, sizeof(s), 1) && io(fd, (void *)p, n, 1);
}
static unsigned char *recv_blob(int fd, size_t *n) {
    uint64_t s; unsigned char *p;
    if (!io(fd, &s, sizeof(s), 0) || !s || s > 1048576) return NULL;
    *n = (size_t)s; p = OPENSSL_malloc(*n);
    if (!p || !io(fd, p, *n, 0)) { OPENSSL_free(p); return NULL; }
    return p;
}
static int load(struct state *s, const char *path) {
    memset(s, 0, sizeof(*s)); s->ctx = OSSL_LIB_CTX_new();
    if (!s->ctx || !OSSL_PROVIDER_set_default_search_path(s->ctx, path)) return 0;
    s->def = OSSL_PROVIDER_load(s->ctx, "default");
    s->kpqc = OSSL_PROVIDER_load(s->ctx, "autobricks-kpqc");
    return s->def && s->kpqc;
}
static void unload(struct state *s) { OSSL_PROVIDER_unload(s->kpqc);
    OSSL_PROVIDER_unload(s->def); OSSL_LIB_CTX_free(s->ctx); }
static EVP_PKEY *keygen(OSSL_LIB_CTX *ctx, const char *name) {
    EVP_PKEY_CTX *c = EVP_PKEY_CTX_new_from_name(ctx, name, PROP); EVP_PKEY *k = NULL;
    if (!c || EVP_PKEY_keygen_init(c) <= 0 || EVP_PKEY_generate(c, &k) <= 0) {
        EVP_PKEY_free(k); k = NULL; } EVP_PKEY_CTX_free(c); return k;
}
static unsigned char *export_pub(EVP_PKEY *k, size_t *n) {
    OSSL_PARAM *ps = NULL; const OSSL_PARAM *p; unsigned char *out = NULL;
    if (EVP_PKEY_todata(k, EVP_PKEY_PUBLIC_KEY, &ps) <= 0) return NULL;
    p = OSSL_PARAM_locate_const(ps, OSSL_PKEY_PARAM_PUB_KEY);
    if (p && p->data && p->data_size) { *n = p->data_size; out = OPENSSL_memdup(p->data, *n); }
    OSSL_PARAM_free(ps); return out;
}
static EVP_PKEY *import_pub(OSSL_LIB_CTX *ctx, const char *name,
                            unsigned char *p, size_t n) {
    EVP_PKEY_CTX *c = EVP_PKEY_CTX_new_from_name(ctx, name, PROP); EVP_PKEY *k = NULL;
    OSSL_PARAM ps[2] = { OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_PUB_KEY, p, n),
                         OSSL_PARAM_construct_end() };
    if (!c || EVP_PKEY_fromdata_init(c) <= 0 ||
        EVP_PKEY_fromdata(c, &k, EVP_PKEY_PUBLIC_KEY, ps) <= 0) { EVP_PKEY_free(k); k = NULL; }
    EVP_PKEY_CTX_free(c); return k;
}
static int sig_a(const char *path, const char *name, int fd) {
    struct state s; EVP_PKEY *k = NULL; EVP_MD_CTX *m = NULL; unsigned char *pk = NULL,*sig = NULL;
    size_t pkn=0,sn=0; int ok=0; if (!load(&s,path)) return 0; k=keygen(s.ctx,name);
    pk=k?export_pub(k,&pkn):NULL; m=EVP_MD_CTX_new();
    if (!pk||!m||EVP_DigestSignInit_ex(m,NULL,NULL,s.ctx,PROP,k,NULL)<=0||
        EVP_DigestSign(m,NULL,&sn,msg,sizeof(msg)-1)<=0) goto out;
    sig=OPENSSL_malloc(sn); if (!sig||EVP_DigestSign(m,sig,&sn,msg,sizeof(msg)-1)<=0||
        !send_blob(fd,pk,pkn)||!send_blob(fd,sig,sn)) goto out;
    ok=1;
out: OPENSSL_clear_free(sig,sn);OPENSSL_free(pk);EVP_MD_CTX_free(m);EVP_PKEY_free(k);unload(&s);return ok;
}
static int sig_b(const char *path,const char *name,int fd) {
    struct state s; EVP_PKEY *k=NULL,*other=NULL;EVP_MD_CTX *m=NULL;unsigned char *pk=NULL,*sig=NULL;
    size_t pkn=0,sn=0;int ok=0;if(!load(&s,path))return 0;pk=recv_blob(fd,&pkn);sig=recv_blob(fd,&sn);
    k=pk?import_pub(s.ctx,name,pk,pkn):NULL;m=EVP_MD_CTX_new();
    if(!sig||!k||!m||EVP_DigestVerifyInit_ex(m,NULL,NULL,s.ctx,PROP,k,NULL)<=0||
       EVP_DigestVerify(m,sig,sn,msg,sizeof(msg)-1)!=1)goto out;
    sig[0]^=1;if(EVP_DigestVerifyInit_ex(m,NULL,NULL,s.ctx,PROP,k,NULL)<=0||
       EVP_DigestVerify(m,sig,sn,msg,sizeof(msg)-1)==1)goto out;
    sig[0]^=1;
    EVP_MD_CTX_free(m);
    m=EVP_MD_CTX_new();
    other=keygen(s.ctx,name);if(!m||!other||EVP_DigestVerifyInit_ex(m,NULL,NULL,s.ctx,PROP,other,NULL)<=0||
       EVP_DigestVerify(m,sig,sn,msg,sizeof(msg)-1)==1)goto out;
    ok=1;
out:OPENSSL_free(sig);OPENSSL_free(pk);EVP_MD_CTX_free(m);EVP_PKEY_free(other);EVP_PKEY_free(k);unload(&s);return ok;
}
static int derive(const unsigned char *ss,size_t ssn,const unsigned char *ct,size_t ctn,unsigned char out[32]){
    EVP_MD_CTX *m=EVP_MD_CTX_new();unsigned int n=0;int ok=m&&EVP_DigestInit_ex(m,EVP_sha256(),NULL)>0&&
      EVP_DigestUpdate(m,"Autobricks-KpqC-1.0.3",22)>0&&EVP_DigestUpdate(m,ss,ssn)>0&&EVP_DigestUpdate(m,ct,ctn)>0&&
      EVP_DigestFinal_ex(m,out,&n)>0&&n==32;EVP_MD_CTX_free(m);return ok;
}
static int seal(const unsigned char key[32],unsigned char iv[12],unsigned char **out,size_t *outn,unsigned char tag[16]){
    EVP_CIPHER_CTX*c=EVP_CIPHER_CTX_new();int n=0,total=0;*out=OPENSSL_malloc(sizeof(msg)-1);
    int ok=c&&*out&&RAND_bytes(iv,12)>0&&EVP_EncryptInit_ex(c,EVP_aes_256_gcm(),NULL,NULL,NULL)>0&&
      EVP_CIPHER_CTX_ctrl(c,EVP_CTRL_AEAD_SET_IVLEN,12,NULL)>0&&EVP_EncryptInit_ex(c,NULL,NULL,key,iv)>0&&
      EVP_EncryptUpdate(c,*out,&n,msg,sizeof(msg)-1)>0;
    if(ok){total=n;ok=EVP_EncryptFinal_ex(c,*out+total,&n)>0;total+=n;}
    if(ok)ok=EVP_CIPHER_CTX_ctrl(c,EVP_CTRL_AEAD_GET_TAG,16,tag)>0;
    *outn=(size_t)total;EVP_CIPHER_CTX_free(c);if(!ok){OPENSSL_free(*out);*out=NULL;}return ok;
}
static int open_message(const unsigned char key[32],const unsigned char iv[12],const unsigned char *in,size_t inn,const unsigned char tag[16]){
    EVP_CIPHER_CTX*c=EVP_CIPHER_CTX_new();unsigned char*out=OPENSSL_malloc(inn+1);int n=0,total=0;
    int ok=c&&out&&EVP_DecryptInit_ex(c,EVP_aes_256_gcm(),NULL,NULL,NULL)>0&&
      EVP_CIPHER_CTX_ctrl(c,EVP_CTRL_AEAD_SET_IVLEN,12,NULL)>0&&EVP_DecryptInit_ex(c,NULL,NULL,key,iv)>0&&
      EVP_DecryptUpdate(c,out,&n,in,(int)inn)>0;
    if(ok){total=n;ok=EVP_CIPHER_CTX_ctrl(c,EVP_CTRL_AEAD_SET_TAG,16,(void*)tag)>0&&EVP_DecryptFinal_ex(c,out+total,&n)>0;total+=n;}
    ok=ok&&(size_t)total==sizeof(msg)-1&&CRYPTO_memcmp(out,msg,sizeof(msg)-1)==0;
    OPENSSL_clear_free(out,inn+1);EVP_CIPHER_CTX_free(c);return ok;
}
static const char *signature_for_kem(const char *name){
    if(strstr(name,"864")||strstr(name,"-3"))return "AIMer-192f";
    if(strstr(name,"1152")||strstr(name,"-5"))return "AIMer-256f";
    return "AIMer-128f";
}
static int transcript(const unsigned char*ct,size_t ctn,const unsigned char*encrypted,size_t en,const unsigned char iv[12],const unsigned char tag[16],unsigned char out[32]){
    EVP_MD_CTX*m=EVP_MD_CTX_new();unsigned int n=0;int ok=m&&EVP_DigestInit_ex(m,EVP_sha256(),NULL)>0&&EVP_DigestUpdate(m,ct,ctn)>0&&EVP_DigestUpdate(m,encrypted,en)>0&&EVP_DigestUpdate(m,iv,12)>0&&EVP_DigestUpdate(m,tag,16)>0&&EVP_DigestFinal_ex(m,out,&n)>0&&n==32;EVP_MD_CTX_free(m);return ok;
}
static unsigned char *sign_transcript(OSSL_LIB_CTX*ctx,EVP_PKEY*k,const unsigned char digest_value[32],size_t*n){
    EVP_MD_CTX*m=EVP_MD_CTX_new();unsigned char*out=NULL;if(!m||EVP_DigestSignInit_ex(m,NULL,NULL,ctx,PROP,k,NULL)<=0||EVP_DigestSign(m,NULL,n,digest_value,32)<=0)goto done;
    out=OPENSSL_malloc(*n);if(!out||EVP_DigestSign(m,out,n,digest_value,32)<=0){OPENSSL_free(out);out=NULL;}
done:EVP_MD_CTX_free(m);return out;
}
static int verify_transcript(OSSL_LIB_CTX*ctx,EVP_PKEY*k,const unsigned char digest_value[32],const unsigned char*sig,size_t sn){
    EVP_MD_CTX*m=EVP_MD_CTX_new();int ok=m&&EVP_DigestVerifyInit_ex(m,NULL,NULL,ctx,PROP,k,NULL)>0&&EVP_DigestVerify(m,sig,sn,digest_value,32)==1;EVP_MD_CTX_free(m);return ok;
}
static int kem_a(const char *path,const char *name,int outfd,int infd){
    struct state s;EVP_PKEY*k=NULL,*signer=NULL;EVP_PKEY_CTX*c=NULL;unsigned char*pk=NULL,*ct=NULL,*ss=NULL,*encrypted=NULL,*sigpk=NULL,*sig=NULL;unsigned char key[32],iv[12],tag[16],td[32];
    size_t pkn=0,ctn=0,ssn=0,en=0,sigpkn=0,sn=0;int ok=0;if(!load(&s,path))return 0;k=keygen(s.ctx,name);pk=k?export_pub(k,&pkn):NULL;
    if(!pk||!send_blob(outfd,pk,pkn))goto out;
    ct=recv_blob(infd,&ctn);encrypted=recv_blob(infd,&en);if(!ct||!encrypted||!io(infd,iv,12,0)||!io(infd,tag,16,0))goto out;
    sigpk=recv_blob(infd,&sigpkn);sig=recv_blob(infd,&sn);signer=sigpk?import_pub(s.ctx,signature_for_kem(name),sigpk,sigpkn):NULL;
    if(!sig||!signer||!transcript(ct,ctn,encrypted,en,iv,tag,td)||!verify_transcript(s.ctx,signer,td,sig,sn))goto out;
    c=EVP_PKEY_CTX_new_from_pkey(s.ctx,k,PROP);if(!c||EVP_PKEY_decapsulate_init(c,NULL)<=0||
      EVP_PKEY_decapsulate(c,NULL,&ssn,ct,ctn)<=0)goto out;
    ss=OPENSSL_malloc(ssn);
    if(!ss||EVP_PKEY_decapsulate(c,ss,&ssn,ct,ctn)<=0||!derive(ss,ssn,ct,ctn,key)||!open_message(key,iv,encrypted,en,tag))goto out;
    tag[0]^=1;if(open_message(key,iv,encrypted,en,tag))goto out;
    ok=1;
out:OPENSSL_cleanse(key,32);OPENSSL_cleanse(td,32);OPENSSL_clear_free(ss,ssn);OPENSSL_free(sig);OPENSSL_free(sigpk);OPENSSL_free(encrypted);OPENSSL_free(ct);OPENSSL_free(pk);EVP_PKEY_CTX_free(c);EVP_PKEY_free(signer);EVP_PKEY_free(k);unload(&s);return ok;
}
static int kem_b(const char *path,const char *name,int infd,int outfd){
    struct state s;EVP_PKEY*k=NULL,*signer=NULL;EVP_PKEY_CTX*c=NULL;unsigned char*pk=NULL,*ct=NULL,*ss=NULL,*encrypted=NULL,*sigpk=NULL,*sig=NULL;unsigned char key[32],iv[12],tag[16],td[32];
    size_t pkn=0,ctn=0,ssn=0,en=0,sigpkn=0,sn=0;int ok=0;if(!load(&s,path))return 0;pk=recv_blob(infd,&pkn);k=pk?import_pub(s.ctx,name,pk,pkn):NULL;
    c=k?EVP_PKEY_CTX_new_from_pkey(s.ctx,k,PROP):NULL;if(!c||EVP_PKEY_encapsulate_init(c,NULL)<=0||
      EVP_PKEY_encapsulate(c,NULL,&ctn,NULL,&ssn)<=0)goto out;
    ct=OPENSSL_malloc(ctn);ss=OPENSSL_malloc(ssn);
    signer=keygen(s.ctx,signature_for_kem(name));sigpk=signer?export_pub(signer,&sigpkn):NULL;
    if(!ct||!ss||!signer||!sigpk||EVP_PKEY_encapsulate(c,ct,&ctn,ss,&ssn)<=0||!derive(ss,ssn,ct,ctn,key)||
      !seal(key,iv,&encrypted,&en,tag)||!transcript(ct,ctn,encrypted,en,iv,tag,td)||(sig=sign_transcript(s.ctx,signer,td,&sn))==NULL||
      !send_blob(outfd,ct,ctn)||!send_blob(outfd,encrypted,en)||!io(outfd,iv,12,1)||!io(outfd,tag,16,1)||!send_blob(outfd,sigpk,sigpkn)||!send_blob(outfd,sig,sn))goto out;
    ok=1;
out:OPENSSL_cleanse(key,32);OPENSSL_cleanse(td,32);OPENSSL_clear_free(ss,ssn);OPENSSL_clear_free(sig,sn);OPENSSL_free(sigpk);OPENSSL_free(encrypted);OPENSSL_free(ct);OPENSSL_free(pk);EVP_PKEY_CTX_free(c);EVP_PKEY_free(signer);EVP_PKEY_free(k);unload(&s);return ok;
}
static int waited(pid_t p){int s;return waitpid(p,&s,0)==p&&WIFEXITED(s)&&!WEXITSTATUS(s);}
static int run_sig(const char*self,const char*path_a,const char*lib_a,const char*path_b,const char*lib_b,const char*name){int p[2];pid_t a,b;char fd[24];if(pipe(p))return 0;
 b=fork();if(!b){close(p[1]);setenv("LD_LIBRARY_PATH",lib_b,1);snprintf(fd,sizeof(fd),"%d",p[0]);execl(self,self,"sig-b",path_b,name,fd,NULL);_exit(127);}
 a=fork();if(!a){close(p[0]);setenv("LD_LIBRARY_PATH",lib_a,1);snprintf(fd,sizeof(fd),"%d",p[1]);execl(self,self,"sig-a",path_a,name,fd,NULL);_exit(127);}
 close(p[0]);close(p[1]);return waited(a)&&waited(b);}
static int run_kem(const char*self,const char*path_a,const char*lib_a,const char*path_b,const char*lib_b,const char*name){int ab[2],ba[2];pid_t a,b;char i[24],o[24];if(pipe(ab)||pipe(ba))return 0;
 a=fork();if(!a){close(ab[0]);close(ba[1]);setenv("LD_LIBRARY_PATH",lib_a,1);snprintf(o,sizeof(o),"%d",ab[1]);snprintf(i,sizeof(i),"%d",ba[0]);execl(self,self,"kem-a",path_a,name,o,i,NULL);_exit(127);}
 b=fork();if(!b){close(ab[1]);close(ba[0]);setenv("LD_LIBRARY_PATH",lib_b,1);snprintf(i,sizeof(i),"%d",ab[0]);snprintf(o,sizeof(o),"%d",ba[1]);execl(self,self,"kem-b",path_b,name,i,o,NULL);_exit(127);}
 close(ab[0]);close(ab[1]);close(ba[0]);close(ba[1]);return waited(a)&&waited(b);}
int main(int argc,char**argv){static const char*sigs[]={"AIMer-128f","AIMer-128s","AIMer-192f","AIMer-192s","AIMer-256f","AIMer-256s","HAETAE-2","HAETAE-3","HAETAE-5"};
 static const char*kems[]={"NTRUplus-768","NTRUplus-864","NTRUplus-1152","SMAUG-T-1","SMAUG-T-3","SMAUG-T-5","SMAUG-T-T"};size_t x;
 if(argc==5&&!strcmp(argv[1],"sig-a"))return sig_a(argv[2],argv[3],atoi(argv[4]))?0:1;
 if(argc==5&&!strcmp(argv[1],"sig-b"))return sig_b(argv[2],argv[3],atoi(argv[4]))?0:1;
 if(argc==6&&!strcmp(argv[1],"kem-a"))return kem_a(argv[2],argv[3],atoi(argv[4]),atoi(argv[5]))?0:1;
 if(argc==6&&!strcmp(argv[1],"kem-b"))return kem_b(argv[2],argv[3],atoi(argv[4]),atoi(argv[5]))?0:1;
 if(argc!=6||strcmp(argv[1],"--matrix"))return 2;
 for(x=0;x<sizeof(sigs)/sizeof(*sigs);x++){if(!run_sig(argv[0],argv[2],argv[3],argv[4],argv[5],sigs[x]))return 1;printf("[PROCESS][PASS] profile=%s operation=signature\n",sigs[x]);}
 for(x=0;x<sizeof(kems)/sizeof(*kems);x++){if(!run_kem(argv[0],argv[2],argv[3],argv[4],argv[5],kems[x]))return 1;printf("[PROCESS][PASS] profile=%s operation=signed-kem-aes-256-gcm-message\n",kems[x]);}
 puts("[PROCESS][RESULT] PASS profiles=16");return 0;}

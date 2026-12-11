#include "store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static product *findproduct(store *s,const char *id);
static void freebatches(product *p) {//釋放單一商品批次
    batch *cur=p->head;
    while (cur!=NULL){
        batch *next=cur->next;
        free(cur);
        cur=next;
    }
    p->head=NULL;
    p->tail=NULL;
}
static void freestore(store *s){//釋放商店所有商品和購物車
    product *cur=s->products;
    while(cur!=NULL){
        product *next=cur->next;
        freebatches(cur);
        free(cur);
        cur=next;
    }
    s->products=NULL;
    cart *c=s->carts;
    while(c!=NULL){
        cart *nextc=c->next;
        cartitem *it=c->items;
        while(it!=NULL){
            cartitem *nextit=it->next;
            free(it);
            it=nextit;
        }
        free(c);
        c=nextc;
    }
    s->carts=NULL;
}
static product *createproduct(const char *id, const char *name){//配新商品
    product *p=malloc(1*sizeof(*p));
    if (p==NULL){
        return NULL;
    }
    strncpy(p->id,id,sizeof(p->id)-1);
    p->id[sizeof(p->id)-1]='\0';
    strncpy(p->name,name,sizeof(p->name)-1);
    p->name[sizeof(p->name)-1]='\0';
    p->hasprice=0;
    p->price=0;
    p->head=NULL;
    p->tail=NULL;
    p->next=NULL;
    return p;
}
static product *findproduct(store *s,const char *id){//依照id找商品
    product *cur=s->products;
    while(cur!=NULL){
        if(strcmp(cur->id,id)==0){
            return cur;
        }
        cur=cur->next;
    }
    return NULL;
}
static int addbatch(store *s,product *p,int qty,int unitcost){//建新的批次
    batch *b=malloc(sizeof(*b));
    if(b==NULL){
            return 0;
    }
    b->id=s->nextbatchid;
    s->nextbatchid++;
    b->qty=qty;
    b->unitcost=unitcost;
    b->next=NULL;
    if(p->tail==NULL){
            p->head=b;
            p->tail=b;
    }else{
        p->tail->next=b;
        p->tail=b;
        }
    return 1;
}
static int setprice(store *s,const char *id,int price){//設價格
    product *p=findproduct(s,id);
    if(p==NULL||price<=0){
        return 0;
    }
    p->hasprice=1;
    p->price=price;
    return 1;
}
static long long consumebatches(product *p,int need){//扣數量回傳成本或-1
    long long cost=0;
    while(need>0&&p->head!=NULL){
        batch *b=p->head;
        int take=need;
        if(b->qty<need){
            take=b->qty;
        }
        long long batchcost=(long long)take*b->unitcost;
        cost=cost+batchcost;
        b->qty=b->qty-take;
        need=need-take;
        if(b->qty==0){
            p->head=b->next;
            if(p->head==NULL){
                p->tail=NULL;
            }
            free(b);
        }
    }
    if(need>0){
        return -1;
    }else{
        return cost;
    }
}
static int totalstock(const product *p){//把商品批次加總傳總數
    int sum=0;
    const batch *b=p->head;
    while(b!=NULL){
        sum=sum+b->qty;
        b=b->next;
    }
    return sum;
}
static product *pickgiftproduct(store *s){//找禮物
    product *cur=s->products;
    product *best=NULL;
    long long bestscore=0;
    while(cur!=NULL){
        if(cur->hasprice!=0&&cur->head!=NULL&&totalstock(cur)>0){
            long long score=(long long)(cur->price)-(long long)(cur->head->unitcost);
            if(best==NULL||score<bestscore||(score==bestscore&&strcmp(cur->id,best->id)<0)){
                best=cur;
                bestscore=score;
            }
        }
        cur=cur->next;
    }
    return best;
}
static void printquery(store *s,const char *id){//查商品
    product *p=findproduct(s,id);
    if(p==NULL){
        printf("ERR NO_PRODUCT\n");
        return;
    }
    int stock=totalstock(p);
    printf("QUERY %s %s ",p->id,p->name);
    if(p->hasprice==0){
        printf("price=none stock=%d\n",stock);
    }else{
        printf("price=%d stock=%d\n",p->price,stock);
    }
    batch *b=p->head;
    while(b!=NULL){
        printf("  #%d qty=%d cost=%d\n",b->id,b->qty,b->unitcost);
        b=b->next;
    }
}
static void printreport(const store *s){//印出
    printf("REPORT\n");
    const product *p=s->products;
    while(p!=NULL){
        int stock=totalstock(p);
        if(stock>0){
            long long value=0;
            const batch *b=p->head;
            while(b!=NULL){
                long long bval=(long long)b->qty*b->unitcost;
                value=value+bval;
                b=b->next;
            }
            printf("  %s stock=%d value=%lld\n",p->id,stock,value);
        }
        p=p->next;
    }
    long long profit=s->revenue-s->cogs-s->giftcost;
    printf("REVENUE %lld\nCOGS %lld\nGIFTCOST %lld\nPROFIT %lld\n",s->revenue,s->cogs,s->giftcost,profit);
}
static cart *findcart(store *s,const char *cid){//幫checkout找購物車cid
    cart *c=s->carts;
    while(c!=NULL){
        if(c->isopen!=0&&strcmp(c->id,cid)==0){
            return c;
        }
        c=c->next;
    }
    return NULL;
}
static int opencart(store *s,const char *cid){//創造購物車
    cart *c=malloc(sizeof(cart));
    if(c==NULL){
        return 0;
    }
    strncpy(c->id,cid,sizeof(c->id)-1);
    c->id[sizeof(c->id)-1]='\0';
    c->isopen=1;
    c->items=NULL;
    c->next=s->carts;
    s->carts=c;
    return 1;
}
static int addtocart(store *s,const char *cid,const char *pid,int qty){//加商品給購物車
    cart *c=findcart(s,cid);
    if(c==NULL){
        printf("ERR NO_CART\n");
        return 0;
    }
    product *p=findproduct(s,pid);
    if(p==NULL){
        printf("ERR NO_PRODUCT\n");
        return 0;
    }
    cartitem *cur=c->items;
    while(cur!=NULL){
        if(strcmp(cur->pid,pid)==0){
            cur->qty=cur->qty+qty;
            printf("OK ADD %s %s %d\n",cid,pid,cur->qty);
            return 1;
        }
        cur=cur->next;
    }
    cartitem *item=malloc(sizeof(cartitem));
    if(item==NULL){
        return 0;
    }
    strncpy(item->pid,pid,sizeof(item->pid)-1);
    item->pid[sizeof(item->pid)-1]='\0';
    item->qty=qty;
    item->next=c->items;
    c->items=item;
    printf("OK ADD %s %s %d\n",cid,pid,item->qty);
    return 1;
}
static int finditemqty(const cart *c,const char *pid){//看pid買幾個
    const cartitem *cur=c->items;
    while(cur!=NULL){
        if(strcmp(cur->pid,pid)==0){
            return cur->qty;
        }
        cur=cur->next;
    }
    return 0;
}
static void sortitems(cartitem **arr,int count){//排購物車商品 依照id
    int i=0;
    while(i<count){
        int j=0;
        while(j<count-1-i){
            if(strcmp(arr[j]->pid,arr[j+1]->pid)>0){//ASC2排
                cartitem *tmp=arr[j];
                arr[j]=arr[j+1];
                arr[j+1]=tmp;
            }
            j=j+1;
        }
        i=i+1;
    }
}
static void docheckout(store *s,const char *cid){//結帳
    cart *c=findcart(s,cid);
    if(c==NULL){
        printf("ERR NO_CART\n");
        return;
    }
    int count=0;
    cartitem *it=c->items;
    while(it!=NULL){
        count=count+1;
        it=it->next;
    }
    cartitem *arr[105];
    int idx=0;
    it=c->items;
    while(it!=NULL&&idx<105){
        arr[idx]=it;
        idx=idx+1;
        it=it->next;
    }
    sortitems(arr,count);
    int i=0;
    while(i<count){
        product *p=findproduct(s,arr[i]->pid);
        if(p==NULL){
            printf("ERR NO_PRODUCT\n");
            c->isopen=0;
            return;
        }
        if(p->hasprice==0){
            printf("ERR NO_PRICE\n");
            c->isopen=0;
            return;
        }
        int stock=totalstock(p);
        if(stock<arr[i]->qty){
            printf("ERR INSUFFICIENT %s\n",p->id);
            c->isopen=0;
            return;
        }
        i=i+1;
    }
    int aq=0;
    if(s->haspromot!=0){
        aq=finditemqty(c,s->promotarget);
    }
    printf("RECEIPT %s\n",c->id);
    long long total=0;
    long long cost=0;
    i=0;
    while(i<count){
        product *p=findproduct(s,arr[i]->pid);
        int pct=100;
        if(s->haspromot!=0&&aq>=s->promominqty&&strcmp(p->id,s->promodisctarget)==0){
            pct=s->promopct;
        }
        long long num=(long long)p->price*arr[i]->qty;
        num=num*pct+50;
        long long sub=num/100;
        total=total+sub;
        long long itemcost=consumebatches(p,arr[i]->qty);
        cost=cost+itemcost;
        if(pct!=100){
            printf("  %s x%d @%d *%d%% = %lld\n",p->id,arr[i]->qty,p->price,pct,sub);
        }else{
            printf("  %s x%d @%d = %lld\n",p->id,arr[i]->qty,p->price,sub);
        }
        i=i+1;
    }
    printf("TOTAL %lld\n",total);
    printf("COST %lld\n",cost);
    int want=(int)(total/1000);
    int given=0;
    long long roundgiftcost=0;
    int g=0;
    while(g<want){
        product *gp=pickgiftproduct(s);
        if(gp==NULL){
            break;
        }
        int gunitcost=gp->head->unitcost;
        long long gcost=consumebatches(gp,1);
        if(gcost<0){
            break;
        }
        roundgiftcost=roundgiftcost+gcost;
        s->giftcost=s->giftcost+gcost;
        given=given+1;
        printf("GIFT %s @%d\n",gp->id,gunitcost);
        g=g+1;
    }
    if(given==0){
        printf("GIFT none\n");
    }
    if(given<want){
        printf("GIFT_SHORT %d\n",want-given);
    }
    long long profit=total-cost-roundgiftcost;
    printf("PROFIT %lld\n",profit);
    s->revenue=s->revenue+total;
    s->cogs=s->cogs+cost;
    c->isopen=0;
}
static void stripnewline(char *str){//移除換行
    size_t len=strlen(str);
    while(len>0&&(str[len-1]=='\n'||str[len-1]=='\r')){
        str[len-1]='\0';
        len--;
    }
}
static void closeallcarts(store *s){//關閉所有購物車
    cart *c=s->carts;
    while(c!=NULL){
        c->isopen=0;
        c=c->next;
    }
}
static void resetstoredata(store *s){//清空商店資料
    freestore(s);
    s->products=NULL;
    s->nextbatchid=1;
    s->revenue=0;
    s->cogs=0;
    s->giftcost=0;
    s->haspromot=0;
    s->promotarget[0]='\0';
    s->promominqty=0;
    s->promodisctarget[0]='\0';
    s->promopct=100;
    s->carts=NULL;
}
static void appendproductsorted(store *s,product *p){//插入新商品 依照id
    p->next=NULL;
    if(s->products==NULL||strcmp(p->id,s->products->id)<0){
        p->next=s->products;
        s->products=p;
        return;
    }
    product *cur=s->products;
    while(cur->next!=NULL&&strcmp(cur->next->id,p->id)<0){
        cur=cur->next;
    }
    p->next=cur->next;
    cur->next=p;
}
static void doimport(store *s,const char *path){//讀取檔案
    FILE *fp=fopen(path,"r");
    if(fp==NULL){
        printf("ERR FILE_OPEN\n");
        return;
    }
    char line[512];
    int imported=0;
    while(fgets(line,sizeof(line),fp)!=NULL){
        stripnewline(line);
        if(line[0]=='\0'){
            continue;
        }
        char *p1=strstr(line,"###");
        if(p1==NULL){
            continue;
        }
        *p1='\0';
        char *pid=line;
        char *rest1=p1+3;

        char *p2=strstr(rest1,"@@@");
        if(p2==NULL){
            continue;
        }
        *p2='\0';
        char *name=rest1;
        char *rest2=p2+3;

        char *p3=strstr(rest2,"&&&");
        if(p3==NULL){
            continue;
        }
        *p3='\0';
        char *qstr=rest2;
        char *cstr=p3+3;

        int qty=(int)strtol(qstr,NULL,10);
        int cost=(int)strtol(cstr,NULL,10);

        product *prod=findproduct(s,pid);
        if(prod==NULL){
            prod=createproduct(pid,name);
            if(prod!=NULL){
                appendproductsorted(s,prod);
            }
        }
        if(prod!=NULL){
            if(addbatch(s,prod,qty,cost)){
                imported=imported+1;
            }
        }
    }
    fclose(fp);
    printf("OK IMPORT %d\n",imported);
}
static void dosave(const store *s,const char *path){//寫入檔案
    FILE *fp=fopen(path,"w");
    if(fp==NULL){
        printf("ERR FILE_OPEN\n");
        return;
    }
    fprintf(fp,"NEXT_BATCH %d\n",s->nextbatchid);

    int pcount=0;
    const product *p=s->products;
    while(p!=NULL){
        pcount=pcount+1;
        p=p->next;
    }
    fprintf(fp,"PRODUCTS %d\n",pcount);
    p=s->products;
    while(p!=NULL){
        int priceval=-1;
        if(p->hasprice!=0){
            priceval=p->price;
        }
        fprintf(fp,"%s %d\n%s\n",p->id,priceval,p->name);
        p=p->next;
    }

    if(s->haspromot!=0){
        fprintf(fp,"PROMO 1\n%s %d %s %d\n",s->promotarget,s->promominqty,s->promodisctarget,s->promopct);
    }else{
        fprintf(fp,"PROMO 0\n");
    }

    fprintf(fp,"TOTALS %lld %lld %lld\n",s->revenue,s->cogs,s->giftcost);

    int bcount=0;
    p=s->products;
    while(p!=NULL){
        const batch *b=p->head;
        while(b!=NULL){
            if(b->qty>0){
                bcount=bcount+1;
            }
            b=b->next;
        }
        p=p->next;
    }
    fprintf(fp,"BATCHES %d\n",bcount);
    p=s->products;
    while(p!=NULL){
        const batch *b=p->head;
        while(b!=NULL){
            if(b->qty>0){
                fprintf(fp,"%s %d %d %d\n",p->id,b->id,b->qty,b->unitcost);
            }
            b=b->next;
        }
        p=p->next;
    }

    fclose(fp);
    printf("OK SAVE\n");
}
static void doload(store *s,const char *path){//讀整個新商店
    FILE *fp=fopen(path,"r");
    if(fp==NULL){
        printf("ERR FILE_OPEN\n");
        return;
    }
    resetstoredata(s);

    char line[512];
    int nextbid=1;
    if(fgets(line,sizeof(line),fp)!=NULL){
        stripnewline(line);
        sscanf(line,"NEXT_BATCH %d",&nextbid);
    }
    s->nextbatchid=nextbid;

    int pcount=0;
    if(fgets(line,sizeof(line),fp)!=NULL){
        stripnewline(line);
        sscanf(line,"PRODUCTS %d",&pcount);
    }
    int i=0;
    while(i<pcount){
        char pid[32];
        int priceval=-1;
        char pname[128];
        pid[0]='\0';
        pname[0]='\0';
        if(fgets(line,sizeof(line),fp)==NULL){
            break;
        }
        stripnewline(line);
        sscanf(line,"%31s %d",pid,&priceval);
        if(fgets(line,sizeof(line),fp)==NULL){
            break;
        }
        stripnewline(line);
        strncpy(pname,line,sizeof(pname)-1);
        pname[sizeof(pname)-1]='\0';
        product *prod=createproduct(pid,pname);
        if(prod!=NULL){
            if(priceval>=0){
                prod->hasprice=1;
                prod->price=priceval;
            }
            appendproductsorted(s,prod);
        }
        i=i+1;
    }

    int pcount_promo=0;
    if(fgets(line,sizeof(line),fp)!=NULL){
        stripnewline(line);
        sscanf(line,"PROMO %d",&pcount_promo);
    }
    if(pcount_promo==1){
        if(fgets(line,sizeof(line),fp)!=NULL){
            stripnewline(line);
            char a[32];
            int n=0;
            char b[32];
            int pct=100;
            if(sscanf(line,"%31s %d %31s %d",a,&n,b,&pct)==4){
                s->haspromot=1;
                strncpy(s->promotarget,a,sizeof(s->promotarget)-1);
                s->promotarget[sizeof(s->promotarget)-1]='\0';
                s->promominqty=n;
                strncpy(s->promodisctarget,b,sizeof(s->promodisctarget)-1);
                s->promodisctarget[sizeof(s->promodisctarget)-1]='\0';
                s->promopct=pct;
            }
        }
    }

    long long rev=0,cogs=0,gcost=0;
    if(fgets(line,sizeof(line),fp)!=NULL){
        stripnewline(line);
        sscanf(line,"TOTALS %lld %lld %lld",&rev,&cogs,&gcost);
    }
    s->revenue=rev;
    s->cogs=cogs;
    s->giftcost=gcost;

    int bcount=0;
    if(fgets(line,sizeof(line),fp)!=NULL){
        stripnewline(line);
        sscanf(line,"BATCHES %d",&bcount);
    }
    int j=0;
    while(j<bcount){
        if(fgets(line,sizeof(line),fp)==NULL){
            break;
        }
        stripnewline(line);
        char pid[32];
        int bid=0,qty=0,ucost=0;
        if(sscanf(line,"%31s %d %d %d",pid,&bid,&qty,&ucost)==4){
            product *prod=findproduct(s,pid);
            if(prod!=NULL){
                batch *bnode=malloc(sizeof(*bnode));
                if(bnode!=NULL){
                    bnode->id=bid;
                    bnode->qty=qty;
                    bnode->unitcost=ucost;
                    bnode->next=NULL;
                    if(prod->tail==NULL){
                        prod->head=bnode;
                        prod->tail=bnode;
                    }else{
                        prod->tail->next=bnode;
                        prod->tail=bnode;
                    }
                }
            }
        }
        j=j+1;
    }

    closeallcarts(s);
    fclose(fp);
    printf("OK LOAD\n");
}
static int runline(store *s,const char *line){//讀指令 印BYE
    char cmd[32];
    if(sscanf(line,"%31s",cmd)!=1){
        return 1;
    }
    if(strcmp(cmd,"IMPORT")==0){
        char path[128];
        if(sscanf(line,"%31s %127s",cmd,path)==2){
            doimport(s,path);
        }
        return 1;
    }
    if(strcmp(cmd,"PRICE")==0){
        char id[32];
        int price=0;
        if(sscanf(line,"%31s %31s %d",cmd,id,&price)==3){
            if(setprice(s,id,price)){
                printf("OK PRICE %s %d\n",id,price);
            }else{
                printf("ERR NO_PRODUCT\n");
            }
        }
        return 1;
    }
    if(strcmp(cmd,"PROMO")==0){
        char a[32];
        int n=0;
        char b[32];
        int p=0;
        if(sscanf(line,"%31s %31s %d %31s %d",cmd,a,&n,b,&p)==5){
            s->haspromot=1;
            strncpy(s->promotarget,a,sizeof(s->promotarget)-1);
            s->promotarget[sizeof(s->promotarget)-1]='\0';
            s->promominqty=n;
            strncpy(s->promodisctarget,b,sizeof(s->promodisctarget)-1);
            s->promodisctarget[sizeof(s->promodisctarget)-1]='\0';
            s->promopct=p;
            printf("OK PROMO\n");
        }
        return 1;
    }
    if(strcmp(cmd,"CART")==0){
        char cid[32];
        if(sscanf(line,"%31s %31s",cmd,cid)==2){
            if(opencart(s,cid)){
                printf("OK CART %s\n",cid);
            }
        }
        return 1;
    }
    if(strcmp(cmd,"ADD")==0){
        char cid[32];
        char pid[32];
        int qty=0;
        if(sscanf(line,"%31s %31s %31s %d",cmd,cid,pid,&qty)==4){
            addtocart(s,cid,pid,qty);
        }
        return 1;
    }
    if(strcmp(cmd,"CHECKOUT")==0){
        char cid[32];
        if(sscanf(line,"%31s %31s",cmd,cid)==2){
            docheckout(s,cid);
        }
        return 1;
    }
    if(strcmp(cmd,"QUERY")==0){
        char id[32];
        if(sscanf(line,"%31s %31s",cmd,id)==2){
            printquery(s,id);
        }
        return 1;
    }
    if(strcmp(cmd,"REPORT")==0){
        printreport(s);
        return 1;
    }
    if(strcmp(cmd,"SAVE")==0){
        char path[128];
        if(sscanf(line,"%31s %127s",cmd,path)==2){
            dosave(s,path);
        }
        return 1;
    }
    if(strcmp(cmd,"LOAD")==0){
        char path[128];
        if(sscanf(line,"%31s %127s",cmd,path)==2){
            doload(s,path);
        }
        return 1;
    }
    if(strcmp(cmd,"QUIT")==0){
        printf("BYE\n");
        return 0;
    }
    return 1;
}
void runstore(void){//
    store s;
    s.products=NULL;
    s.nextbatchid=1;
    s.revenue=0;
    s.cogs=0;
    s.giftcost=0;
    s.haspromot=0;
    s.promotarget[0]='\0';
    s.promominqty=0;
    s.promodisctarget[0]='\0';
    s.promopct=100;
    s.carts=NULL;
    char line[512];
    while(fgets(line,sizeof(line),stdin)!=NULL){
        if(!runline(&s,line)){
            break;
        }
    }
    freestore(&s);
}

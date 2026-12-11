#ifndef store_h
#define store_h
typedef struct batch{
    int id;
    int qty;
    int unitcost;
    struct batch *next;
}batch;
typedef struct product{
    char id[32];
    char name[128];
    int hasprice;
    int price;
    batch *head;
    batch *tail;
    struct product *next;
}product;
typedef struct cartitem{
    char pid[32];
    int qty;
    struct cartitem *next;
}cartitem;
typedef struct cart{
    char id[32];
    int isopen;
    cartitem *items;
    struct cart *next;
}cart;
typedef struct store{
    product *products;
    int nextbatchid;
    long long revenue;
    long long cogs;
    long long giftcost;
    int haspromot;
    char promotarget[32];
    int promominqty;
    char promodisctarget[32];
    int promopct;
    cart *carts;
}store;

void runstore(void);
#endif

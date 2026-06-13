#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef _WIN32
    #include <conio.h>
#else
    #include <termios.h>
    #include <unistd.h>
#endif

/* --------------------------- Constants --------------------------- */
#define MAX_BOOKINGS   200
#define DATA_FILE      "bookings.dat"
#define ADMIN_FILE     "admin.dat"
#define REFUND_RATE    0.80f
#define LINE   "============================================================\n"
#define DLINE  "------------------------------------------------------------\n"

/* --------------------------- Structs ----------------------------- */
typedef struct {
    char username[50];
    char password[50];
} AdminAccount;

typedef struct {
    int   id;
    int   hall;
    int   day, month, year;
    int   startHour24;
    int   startMin;
    int   hours;
    float cost;
    float payment;
    float refund;
    int   isCancelled;
    char  name[100];
    char  phone[20];
    char  email[100];
} Booking;

/* --------------------------- Globals ----------------------------- */
Booking      bookings[MAX_BOOKINGS];
int          bookingCount = 0;
AdminAccount adminAcc;
int          adminSetup = 0; /* 1 = credentials exist */

/* --------------------------- Utility ----------------------------- */
void clearInput(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

void getPassword(char *buf, int maxLen) {
#ifdef _WIN32
    int i = 0; char ch;
    while (i < maxLen - 1) {
        ch = _getch();
        if (ch == '\r' || ch == '\n') break;
        if (ch == '\b') { if (i > 0) { i--; printf("\b \b"); } }
        else { buf[i++] = ch; printf("*"); }
    }
    buf[i] = '\0'; printf("\n");
#else
    struct termios old, nw;
    tcgetattr(STDIN_FILENO, &old);
    nw = old;
    nw.c_lflag &= ~(ECHO | ICANON);
    tcsetattr(STDIN_FILENO, TCSANOW, &nw);
    int i = 0; char ch;
    while (i < maxLen - 1 && read(STDIN_FILENO, &ch, 1) == 1) {
        if (ch == '\n' || ch == '\r') break;
        if (ch == 127 || ch == '\b') {
            if (i > 0) { i--; printf("\b \b"); fflush(stdout); }
        } else { buf[i++] = ch; printf("*"); fflush(stdout); }
    }
    buf[i] = '\0'; printf("\n");
    tcsetattr(STDIN_FILENO, TCSANOW, &old);
#endif
}

float getCostPerHour(int hall) {
    switch (hall) {
        case 1: return 1000.0f;
        case 2: return 3000.0f;
        case 3: return 5000.0f;
        case 4: return 10000.0f;
        default: return 0.0f;
    }
}

const char *hallName(int hall) {
    switch (hall) {
        case 1: return "Small Hall";
        case 2: return "Medium Hall";
        case 3: return "Large Hall";
        case 4: return "VIP Hall";
        default: return "Unknown";
    }
}

void formatTime(int hour24, int min, char *out) {
    int h = hour24 % 12;
    if (h == 0) h = 12;
    sprintf(out, "%02d:%02d %s", h, min, hour24 >= 12 ? "PM" : "AM");
}

/* --------------------------- Admin Credential File --------------- */
void saveAdminFile(void) {
    FILE *fp = fopen(ADMIN_FILE, "wb");
    if (!fp) { printf("  [ERROR] Cannot save admin credentials.\n"); return; }
    fwrite(&adminAcc, sizeof(AdminAccount), 1, fp);
    fclose(fp);
}

int loadAdminFile(void) {
    FILE *fp = fopen(ADMIN_FILE, "rb");
    if (!fp) return 0;
    fread(&adminAcc, sizeof(AdminAccount), 1, fp);
    fclose(fp);
    return 1;
}

/* --------------------------- Booking File ------------------------ */
void saveToFile(void) {
    FILE *fp = fopen(DATA_FILE, "wb");
    if (!fp) { printf("  [ERROR] Could not save bookings.\n"); return; }
    fwrite(&bookingCount, sizeof(int), 1, fp);
    fwrite(bookings, sizeof(Booking), bookingCount, fp);
    fclose(fp);
}

void loadFromFile(void) {
    FILE *fp = fopen(DATA_FILE, "rb");
    if (!fp) return;
    int count = 0;
    fread(&count, sizeof(int), 1, fp);
    if (count >= 0 && count <= MAX_BOOKINGS) {
        fread(bookings, sizeof(Booking), count, fp);
        bookingCount = count;
    }
    fclose(fp);
}

/* --------------------------- Receipt ----------------------------- */
void printReceipt(Booking *b) {
    char ts[20]; formatTime(b->startHour24, b->startMin, ts);
    printf("\n");
    printf(LINE);
    printf("       ***    OFFICIAL RECEIPT   ***\n");
    printf(LINE);
    printf("  Booking ID    : #%d\n", b->id);
    printf(DLINE);
    printf("  CUSTOMER INFORMATION\n");
    printf(DLINE);
    printf("  Name          : %s\n", b->name);
    printf("  Phone         : %s\n", b->phone);
    printf("  Email         : %s\n", b->email);
    printf(DLINE);
    printf("  EVENT DETAILS\n");
    printf(DLINE);
    printf("  Hall          : %s  (Hall %d)\n", hallName(b->hall), b->hall);
    printf("  Date          : %02d-%02d-%04d\n", b->day, b->month, b->year);
    printf("  Start Time    : %s\n", ts);
    printf("  Duration      : %d hour(s)\n", b->hours);
    printf("  Rate / Hour   : Rs. %.2f\n", getCostPerHour(b->hall));
    printf(DLINE);
    printf("  PAYMENT SUMMARY\n");
    printf(DLINE);
    printf("  Total Cost    : Rs. %10.2f\n", b->cost);
    printf("  Amount Paid   : Rs. %10.2f\n", b->payment);
    printf("  Change        : Rs. %10.2f\n", b->payment - b->cost);
    if (b->isCancelled)
        printf("  Refund (80%%) : Rs. %10.2f\n", b->refund);
    printf(DLINE);
    printf("  STATUS        : %s\n", b->isCancelled ? "*** CANCELLED ***" : "CONFIRMED");
    printf(LINE);
    printf("       Thank you for choosing us!\n");
    printf(LINE "\n");
}

/* --------------------------- Overlap Check ----------------------- */
int isHallAvailable(int hall, int day, int month, int year,
                    int startH24, int hours, int excludeID) {
    int endH = startH24 + hours;
    for (int i = 0; i < bookingCount; i++) {
        Booking *b = &bookings[i];
        if (b->isCancelled || b->id == excludeID) continue;
        if (b->hall != hall) continue;
        if (b->day != day || b->month != month || b->year != year) continue;
        int bEnd = b->startHour24 + b->hours;
        if (startH24 < bEnd && endH > b->startHour24) return 0;
    }
    return 1;
}

/* -------------------------------------------------------------------
   STEP 1 — ADMIN LOGIN (required before anything else)
   ------------------------------------------------------------------- */

/* First-ever run: create admin account */
void setupAdmin(void) {
    char u[50], p1[50], p2[50];
    printf("\n" LINE);
    printf("  Create Admin Account\n");
    printf(LINE);

    while (1) {
        printf("  Set Username : "); fgets(u, 50, stdin);
        u[strcspn(u, "\n")] = '\0';
        if (strlen(u) < 3) { printf("  Username must be at least 3 characters.\n"); continue; }
        break;
    }

    while (1) {
        printf("  Set Password : "); getPassword(p1, 50);
        if (strlen(p1) < 6) { printf("  Password must be at least 6 characters.\n"); continue; }
        printf("  Confirm Pass : "); getPassword(p2, 50);
        if (strcmp(p1, p2) != 0) { printf("  Passwords do not match. Try again.\n"); continue; }
        break;
    }

    strcpy(adminAcc.username, u);
    strcpy(adminAcc.password, p1);
    saveAdminFile();
    adminSetup = 1;
    printf("  Admin account created. Please log in.\n" LINE "\n");
}

/* Returns 1 on successful login */
int adminLogin(void) {
    char u[50], p[50];
    int attempts = 3;
    printf("\n" LINE);
    printf("  ADMIN LOGIN\n");
    printf(LINE);

    while (attempts > 0) {
        printf("  Username (%d attempt%s left): ", attempts, attempts==1?"":"s");
        fgets(u, 50, stdin); u[strcspn(u, "\n")] = '\0';
        printf("  Password : "); getPassword(p, 50);

        if (strcmp(u, adminAcc.username) == 0 && strcmp(p, adminAcc.password) == 0) {
            printf("  Login successful!\n" LINE "\n");
            return 1;
        }
        attempts--;
        if (attempts > 0) printf("  Incorrect credentials. Try again.\n\n");
    }
    printf("  Too many failed attempts.\n" LINE "\n");
    return 0;
}

/* Change admin password from within the panel */
void changeAdminPassword(void) {
    char old[50], p1[50], p2[50];
    printf("\n" LINE "  CHANGE PASSWORD\n" LINE);
    printf("  Current Password : "); getPassword(old, 50);
    if (strcmp(old, adminAcc.password) != 0) {
        printf("  Incorrect current password.\n"); return;
    }
    while (1) {
        printf("  New Password     : "); getPassword(p1, 50);
        if (strlen(p1) < 6) { printf("  Minimum 6 characters.\n"); continue; }
        printf("  Confirm Password : "); getPassword(p2, 50);
        if (strcmp(p1, p2) != 0) { printf("  Passwords do not match.\n"); continue; }
        break;
    }
    strcpy(adminAcc.password, p1);
    saveAdminFile();
    printf("  Password updated successfully.\n" LINE "\n");
}

/* -------------------------------------------------------------------
   STEPS 2-6 — Core Features
   ------------------------------------------------------------------- */

/* STEP 2 — Book Hall */
void bookHall(void) {
    if (bookingCount >= MAX_BOOKINGS) { printf("  Booking limit reached!\n"); return; }

    int hall, day, month, year, sh, sm, isPM, hours;
    float cost, payment;
    char name[100], phone[20], email[100], ampm[5];

    printf("\n" LINE "  BOOK A HALL\n" LINE);
    printf("  1. Small Hall    —  Rs.  1,000 / hr\n");
    printf("  2. Medium Hall   —  Rs.  3,000 / hr\n");
    printf("  3. Large Hall    —  Rs.  5,000 / hr\n");
    printf("  4. VIP Hall      —  Rs. 10,000 / hr\n");
    printf(LINE);
    printf("  Choose hall (1-4): ");
    if (scanf("%d", &hall) != 1 || hall < 1 || hall > 4) {
        clearInput(); printf("  Invalid hall.\n"); return;
    }
    clearInput();

    printf("  Customer Name    : "); fgets(name,  100, stdin); name[strcspn(name,"\n")]   = '\0';
    printf("  Phone Number     : "); fgets(phone,  20, stdin); phone[strcspn(phone,"\n")] = '\0';
    printf("  Email Address    : "); fgets(email, 100, stdin); email[strcspn(email,"\n")] = '\0';

    printf("  Event Date (DD MM YYYY): "); scanf("%d %d %d",&day,&month,&year); clearInput();
    printf("  Start Hour  (1-12)     : "); scanf("%d",&sh); clearInput();
    printf("  Start Minute (0-59)    : "); scanf("%d",&sm); clearInput();
    printf("  AM or PM (AM/PM)       : "); scanf("%4s",ampm); clearInput();

    if (sh<1||sh>12||sm<0||sm>59){printf("  Invalid time.\n");return;}
    isPM = (ampm[0]=='P'||ampm[0]=='p') ? 1 : 0;
    int sh24 = sh%12 + (isPM?12:0);

    printf("  Number of Hours        : "); scanf("%d",&hours); clearInput();
    if (hours<1){printf("  Invalid duration.\n");return;}

    if (!isHallAvailable(hall,day,month,year,sh24,hours,-1)) {
        printf("  %s is already booked for that time slot.\n", hallName(hall)); return;
    }

    cost = getCostPerHour(hall) * (float)hours;
    printf("\n  Total Cost   : Rs. %.2f\n", cost);
    printf("  Enter Payment: Rs. "); scanf("%f",&payment); clearInput();
    if (payment < cost) { printf("  Insufficient payment.\n"); return; }

    Booking *b    = &bookings[bookingCount];
    b->id         = 1000 + bookingCount;
    b->hall       = hall;
    b->day=day; b->month=month; b->year=year;
    b->startHour24= sh24; b->startMin=sm;
    b->hours      = hours;
    b->cost       = cost; b->payment=payment; b->refund=0.0f;
    b->isCancelled= 0;
    strcpy(b->name,name); strcpy(b->phone,phone); strcpy(b->email,email);

    bookingCount++;
    saveToFile();
    printReceipt(b);
}

/* STEP 3 — Cancel Booking */
void cancelBooking(void) {
    int id;
    printf("  Enter Booking ID to cancel: "); scanf("%d",&id); clearInput();
    for (int i=0;i<bookingCount;i++) {
        Booking *b=&bookings[i];
        if (b->id==id && !b->isCancelled) {
            b->isCancelled=1;
            b->refund=b->cost*REFUND_RATE;
            printf("  Booking #%d cancelled. Refund: Rs. %.2f\n",id,b->refund);
            saveToFile(); printReceipt(b); return;
        }
    }
    printf("  Booking not found or already cancelled.\n");
}

/* STEP 4 — View All Bookings */
void viewAllBookings(void) {
    printf("\n" LINE "  ALL BOOKINGS  (Total: %d)\n" LINE, bookingCount);
    if (bookingCount==0){printf("  No bookings on record.\n" LINE "\n");return;}
    for (int i=0;i<bookingCount;i++) {
        Booking *b=&bookings[i];
        char ts[20]; formatTime(b->startHour24,b->startMin,ts);
        printf("  #%-6d  %-22s  %s\n",b->id,b->name,hallName(b->hall));
        printf("          Date: %02d-%02d-%04d   Time: %s   (%d hr)\n",
               b->day,b->month,b->year,ts,b->hours);
        printf("          Ph: %-15s  Em: %s\n",b->phone,b->email);
        printf("          Cost: Rs. %-10.2f  Status: %s\n",
               b->cost, b->isCancelled?"CANCELLED":"CONFIRMED");
        if (b->isCancelled&&b->refund>0)
            printf("          Refund paid: Rs. %.2f\n",b->refund);
        printf(DLINE);
    }
}

/* STEP 5 — Search Booking */
void searchBooking(void) {
    int id;
    printf("  Enter Booking ID: "); scanf("%d",&id); clearInput();
    for (int i=0;i<bookingCount;i++)
        if (bookings[i].id==id){printReceipt(&bookings[i]);return;}
    printf("  Booking #%d not found.\n",id);
}

/* STEP 6 — Edit Booking */
void editBooking(void) {
    int id;
    printf("  Enter Booking ID to edit: "); scanf("%d",&id); clearInput();
    for (int i=0;i<bookingCount;i++) {
        Booking *b=&bookings[i];
        if (b->id!=id||b->isCancelled) continue;

        printf("\n  What to edit?\n");
        printf("  1. Customer Info (Name/Phone/Email)\n");
        printf("  2. Date & Time\n");
        printf("  3. Hall\n");
        printf("  4. Duration\n");
        printf("  Choice: ");
        int sub; scanf("%d",&sub); clearInput();

        if (sub==1) {
            printf("  New Name  : "); fgets(b->name, 100,stdin); b->name[strcspn(b->name,"\n")]  ='\0';
            printf("  New Phone : "); fgets(b->phone, 20,stdin); b->phone[strcspn(b->phone,"\n")]='\0';
            printf("  New Email : "); fgets(b->email,100,stdin); b->email[strcspn(b->email,"\n")]='\0';

        } else if (sub==2) {
            int d,m,y,h,mn; char ap[5];
            printf("  New Date (DD MM YYYY): "); scanf("%d %d %d",&d,&m,&y); clearInput();
            printf("  New Start Hour (1-12): "); scanf("%d",&h);  clearInput();
            printf("  New Minute (0-59)    : "); scanf("%d",&mn); clearInput();
            printf("  AM/PM                : "); scanf("%4s",ap); clearInput();
            int pm=(ap[0]=='P'||ap[0]=='p')?1:0;
            int h24=h%12+(pm?12:0);
            if (!isHallAvailable(b->hall,d,m,y,h24,b->hours,id)){
                printf("  Time conflict — edit not applied.\n"); return;
            }
            b->day=d;b->month=m;b->year=y;b->startHour24=h24;b->startMin=mn;

        } else if (sub==3) {
            int nh; printf("  New Hall (1-4): "); scanf("%d",&nh); clearInput();
            if (nh<1||nh>4){printf("  Invalid.\n");return;}
            if (!isHallAvailable(nh,b->day,b->month,b->year,b->startHour24,b->hours,id)){
                printf("  Hall not available.\n"); return;
            }
            b->hall=nh; b->cost=getCostPerHour(nh)*(float)b->hours;
            printf("  Updated cost: Rs. %.2f\n",b->cost);

        } else if (sub==4) {
            int nh; printf("  New Duration (hrs): "); scanf("%d",&nh); clearInput();
            if (nh<1){printf("  Invalid.\n");return;}
            if (!isHallAvailable(b->hall,b->day,b->month,b->year,b->startHour24,nh,id)){
                printf("  Duration conflict.\n"); return;
            }
            b->hours=nh; b->cost=getCostPerHour(b->hall)*(float)nh;
            printf("  Updated cost: Rs. %.2f\n",b->cost);

        } else { printf("  Invalid option.\n"); return; }

        saveToFile();
        printf("  Booking updated!\n");
        printReceipt(b);
        return;
    }
    printf("  Booking not found or already cancelled.\n");
}

/* -------------------------------------------------------------------
   ADMIN PANEL — after successful login shows all 6 steps
   ------------------------------------------------------------------- */
void adminPanel(void) {
    if (!adminLogin()) return;

    int ch;
    do {
        printf("\n" LINE);
        printf("  ADMIN PANEL\n");
        printf(LINE);
        printf("  2. Book Hall\n");
        printf("  3. Cancel Booking\n");
        printf("  4. View All Bookings\n");
        printf("  5. Search Booking\n");
        printf("  6. Edit Booking\n");
        printf(DLINE);
        printf("  7. Change Password\n");
        printf("  8. Logout\n");
        printf(LINE);
        printf("  Choice: "); scanf("%d",&ch); clearInput();

        switch(ch){
            case 2: bookHall();            break;
            case 3: cancelBooking();       break;
            case 4: viewAllBookings();     break;
            case 5: searchBooking();       break;
            case 6: editBooking();         break;
            case 7: changeAdminPassword(); break;
            case 8: printf("  Logged out.\n"); break;
            default: printf("  Invalid option.\n");
        }
    } while (ch != 8);
}

/* --------------------------- Main -------------------------------- */
int main(void) {
    /* Load saved credentials and bookings */
    adminSetup = loadAdminFile();
    loadFromFile();

    /* If no admin exists yet, force setup */
    if (!adminSetup) setupAdmin();

    /* The ONLY entry point is Admin Login (Step 1) */
    printf("\n" LINE);
    printf("        Hall Booking System\n");
    printf(LINE);
    printf("  Please log in to continue.\n\n");

    adminPanel();

    printf("\n  Thank you for choosing us! Goodbye.\n\n");
    return 0;
}

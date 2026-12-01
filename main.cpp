/*
 * Flight Ticket Booking System
 * ----------------------------
 * A terminal-based, menu-driven flight reservation simulator written in C++
 * (using C standard library facilities such as <cstdlib>, <ctime>, <cctype>).
 *
 * Features:
 *   - View / search flights
 *   - Book tickets for multiple passengers with seat selection
 *   - Age-based fare rules (infant / child / senior discounts)
 *   - Cancel tickets with refund calculation
 *   - Look up a booking by PNR
 *   - Admin panel to add flights (password protected)
 *   - Persistent storage in plain text files (flights.txt, bookings.txt)
 */

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// ----------------------------------------------------------------------------
// Configuration
// ----------------------------------------------------------------------------
static const char *FLIGHTS_FILE = "flights.txt";
static const char *BOOKINGS_FILE = "bookings.txt";
static const char *ADMIN_PASSWORD = "admin123";
static const int MAX_PASSENGERS_PER_BOOKING = 5;
static const int SEATS_PER_ROW = 6;
static const double REFUND_RATE = 0.80;  // 80% refund on cancellation

// ----------------------------------------------------------------------------
// Data models
// ----------------------------------------------------------------------------
struct Flight {
    string id;
    string from;
    string to;
    string date;  // DD-MM-YYYY
    string time;  // HH:MM
    int totalSeats;
    double price;
};

struct Booking {
    string pnr;
    string flightId;
    string name;
    int age;
    int seat;
    double fare;
};

// ----------------------------------------------------------------------------
// String / input helpers
// ----------------------------------------------------------------------------
static string trim(const string &s) {
    size_t b = 0, e = s.size();
    while (b < e && isspace(static_cast<unsigned char>(s[b]))) b++;
    while (e > b && isspace(static_cast<unsigned char>(s[e - 1]))) e--;
    return s.substr(b, e - b);
}

static string toLower(string s) {
    for (size_t i = 0; i < s.size(); i++)
        s[i] = static_cast<char>(tolower(static_cast<unsigned char>(s[i])));
    return s;
}

static string toUpper(string s) {
    for (size_t i = 0; i < s.size(); i++)
        s[i] = static_cast<char>(toupper(static_cast<unsigned char>(s[i])));
    return s;
}

static vector<string> split(const string &s, char delim) {
    vector<string> parts;
    string item;
    stringstream ss(s);
    while (getline(ss, item, delim)) parts.push_back(item);
    return parts;
}

static string readLine(const string &prompt) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) {
        cout << "\n\nInput closed. Goodbye!\n";
        exit(0);
    }
    return trim(line);
}

// Reads a non-empty line; '|' is removed because it is our file delimiter.
static string readNonEmpty(const string &prompt) {
    while (true) {
        string s = readLine(prompt);
        s.erase(remove(s.begin(), s.end(), '|'), s.end());
        s = trim(s);
        if (!s.empty()) return s;
        cout << "  ! Input cannot be empty.\n";
    }
}

static bool parseInt(const string &s, int &out) {
    if (s.empty()) return false;
    size_t i = 0;
    if (s[0] == '-') i = 1;
    if (i >= s.size()) return false;
    for (size_t k = i; k < s.size(); k++)
        if (!isdigit(static_cast<unsigned char>(s[k]))) return false;
    if (s.size() > 9) return false;
    out = atoi(s.c_str());
    return true;
}

static int readInt(const string &prompt, int lo, int hi) {
    while (true) {
        int v;
        if (parseInt(readLine(prompt), v) && v >= lo && v <= hi) return v;
        cout << "  ! Please enter a number between " << lo << " and " << hi << ".\n";
    }
}

static double readPositiveDouble(const string &prompt) {
    while (true) {
        string s = readLine(prompt);
        char *end = NULL;
        double v = strtod(s.c_str(), &end);
        if (!s.empty() && end && *end == '\0' && v > 0) return v;
        cout << "  ! Please enter a positive number.\n";
    }
}

static bool readYesNo(const string &prompt) {
    while (true) {
        string s = toLower(readLine(prompt + " (y/n): "));
        if (s == "y" || s == "yes") return true;
        if (s == "n" || s == "no") return false;
        cout << "  ! Please answer y or n.\n";
    }
}

static bool validDate(const string &d) {  // DD-MM-YYYY
    if (d.size() != 10 || d[2] != '-' || d[5] != '-') return false;
    for (size_t i = 0; i < d.size(); i++) {
        if (i == 2 || i == 5) continue;
        if (!isdigit(static_cast<unsigned char>(d[i]))) return false;
    }
    int day = atoi(d.substr(0, 2).c_str());
    int mon = atoi(d.substr(3, 2).c_str());
    int yr = atoi(d.substr(6, 4).c_str());
    if (yr < 2024 || mon < 1 || mon > 12 || day < 1) return false;
    static const int dim[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int maxDay = dim[mon - 1];
    bool leap = (yr % 4 == 0 && yr % 100 != 0) || (yr % 400 == 0);
    if (mon == 2 && leap) maxDay = 29;
    return day <= maxDay;
}

static bool validTime(const string &t) {  // HH:MM
    if (t.size() != 5 || t[2] != ':') return false;
    if (!isdigit(static_cast<unsigned char>(t[0])) || !isdigit(static_cast<unsigned char>(t[1])) ||
        !isdigit(static_cast<unsigned char>(t[3])) || !isdigit(static_cast<unsigned char>(t[4])))
        return false;
    int h = atoi(t.substr(0, 2).c_str());
    int m = atoi(t.substr(3, 2).c_str());
    return h >= 0 && h < 24 && m >= 0 && m < 60;
}

static void line(char c = '-', int n = 78) { cout << string(n, c) << "\n"; }

static void pauseForEnter() { readLine("\nPress Enter to continue..."); }

// ----------------------------------------------------------------------------
// Booking system
// ----------------------------------------------------------------------------
class BookingSystem {
public:
    BookingSystem() {
        loadFlights();
        loadBookings();
    }

    void run();

private:
    vector<Flight> flights;
    vector<Booking> bookings;

    // persistence
    void loadFlights();
    void saveFlights() const;
    void loadBookings();
    void saveBookings() const;
    void seedFlights();

    // lookups
    Flight *findFlight(const string &id);
    Booking *findBooking(const string &pnr);
    bool seatTaken(const string &flightId, int seat) const;
    int seatsAvailable(const Flight &f) const;
    string generatePNR() const;
    static double computeFare(double base, int age, string &category);

    // UI
    void printMenu() const;
    void printFlightTable(const vector<const Flight *> &list) const;
    void showSeatMap(const Flight &f, const vector<int> &pending) const;
    void printTicket(const Booking &b) const;

    // actions
    void viewFlights();
    void searchFlights();
    void bookTicket();
    void cancelTicket();
    void viewBooking();
    void viewAllBookings();
    void adminAddFlight();
};

// ---------------------------- persistence -----------------------------------
void BookingSystem::seedFlights() {
    Flight defaults[] = {
        {"AI101", "Mumbai", "Delhi", "15-12-2026", "06:30", 60, 5200.0},
        {"6E202", "Delhi", "Bengaluru", "16-12-2026", "09:15", 48, 6100.0},
        {"UK303", "Mumbai", "Kolkata", "17-12-2026", "13:45", 36, 7300.0},
        {"SG404", "Chennai", "Mumbai", "18-12-2026", "18:00", 48, 4800.0},
        {"AI505", "Bengaluru", "Hyderabad", "19-12-2026", "21:20", 30, 3200.0},
        {"6E606", "Delhi", "Goa", "20-12-2026", "07:50", 60, 8900.0},
    };
    for (size_t i = 0; i < sizeof(defaults) / sizeof(defaults[0]); i++) flights.push_back(defaults[i]);
    saveFlights();
}

void BookingSystem::loadFlights() {
    ifstream in(FLIGHTS_FILE);
    if (!in) {
        seedFlights();
        return;
    }
    string ln;
    while (getline(in, ln)) {
        if (trim(ln).empty()) continue;
        vector<string> p = split(ln, '|');
        if (p.size() != 7) continue;
        Flight f;
        f.id = p[0];
        f.from = p[1];
        f.to = p[2];
        f.date = p[3];
        f.time = p[4];
        f.totalSeats = atoi(p[5].c_str());
        f.price = atof(p[6].c_str());
        if (f.totalSeats > 0) flights.push_back(f);
    }
    if (flights.empty()) seedFlights();
}

void BookingSystem::saveFlights() const {
    ofstream out(FLIGHTS_FILE);
    if (!out) {
        cout << "  ! Warning: could not write " << FLIGHTS_FILE << "\n";
        return;
    }
    for (size_t i = 0; i < flights.size(); i++) {
        const Flight &f = flights[i];
        out << f.id << '|' << f.from << '|' << f.to << '|' << f.date << '|' << f.time << '|'
            << f.totalSeats << '|' << fixed << setprecision(2) << f.price << "\n";
    }
}

void BookingSystem::loadBookings() {
    ifstream in(BOOKINGS_FILE);
    if (!in) return;
    string ln;
    while (getline(in, ln)) {
        if (trim(ln).empty()) continue;
        vector<string> p = split(ln, '|');
        if (p.size() != 6) continue;
        Booking b;
        b.pnr = p[0];
        b.flightId = p[1];
        b.name = p[2];
        b.age = atoi(p[3].c_str());
        b.seat = atoi(p[4].c_str());
        b.fare = atof(p[5].c_str());
        bookings.push_back(b);
    }
}

void BookingSystem::saveBookings() const {
    ofstream out(BOOKINGS_FILE);
    if (!out) {
        cout << "  ! Warning: could not write " << BOOKINGS_FILE << "\n";
        return;
    }
    for (size_t i = 0; i < bookings.size(); i++) {
        const Booking &b = bookings[i];
        out << b.pnr << '|' << b.flightId << '|' << b.name << '|' << b.age << '|' << b.seat << '|'
            << fixed << setprecision(2) << b.fare << "\n";
    }
}

// ------------------------------ lookups -------------------------------------
Flight *BookingSystem::findFlight(const string &id) {
    string key = toUpper(id);
    for (size_t i = 0; i < flights.size(); i++)
        if (toUpper(flights[i].id) == key) return &flights[i];
    return NULL;
}

Booking *BookingSystem::findBooking(const string &pnr) {
    string key = toUpper(pnr);
    for (size_t i = 0; i < bookings.size(); i++)
        if (bookings[i].pnr == key) return &bookings[i];
    return NULL;
}

bool BookingSystem::seatTaken(const string &flightId, int seat) const {
    for (size_t i = 0; i < bookings.size(); i++)
        if (bookings[i].flightId == flightId && bookings[i].seat == seat) return true;
    return false;
}

int BookingSystem::seatsAvailable(const Flight &f) const {
    int used = 0;
    for (size_t i = 0; i < bookings.size(); i++)
        if (bookings[i].flightId == f.id) used++;
    return f.totalSeats - used;
}

string BookingSystem::generatePNR() const {
    static const char charset[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    const int n = static_cast<int>(sizeof(charset)) - 1;
    while (true) {
        string pnr;
        for (int i = 0; i < 6; i++) pnr += charset[rand() % n];
        bool clash = false;
        for (size_t i = 0; i < bookings.size(); i++)
            if (bookings[i].pnr == pnr) clash = true;
        if (!clash) return pnr;
    }
}

// Conditional fare rules based on passenger age.
double BookingSystem::computeFare(double base, int age, string &category) {
    if (age < 2) {
        category = "Infant (90% off)";
        return base * 0.10;
    } else if (age < 12) {
        category = "Child (50% off)";
        return base * 0.50;
    } else if (age >= 60) {
        category = "Senior (20% off)";
        return base * 0.80;
    }
    category = "Adult";
    return base;
}

// -------------------------------- UI ----------------------------------------
void BookingSystem::printMenu() const {
    cout << "\n";
    line('=');
    cout << "              FLIGHT TICKET BOOKING SYSTEM\n";
    line('=');
    cout << "  1. View all flights\n"
         << "  2. Search flights\n"
         << "  3. Book a ticket\n"
         << "  4. Cancel a ticket\n"
         << "  5. View booking by PNR\n"
         << "  6. View all bookings\n"
         << "  7. Admin: add a flight\n"
         << "  0. Exit\n";
    line('-');
}

void BookingSystem::printFlightTable(const vector<const Flight *> &list) const {
    line();
    cout << left << setw(8) << "Flight" << setw(14) << "From" << setw(14) << "To" << setw(13)
         << "Date" << setw(8) << "Time" << setw(8) << "Seats" << "Fare (INR)\n";
    line();
    for (size_t i = 0; i < list.size(); i++) {
        const Flight &f = *list[i];
        cout << left << setw(8) << f.id << setw(14) << f.from << setw(14) << f.to << setw(13)
             << f.date << setw(8) << f.time << setw(8) << seatsAvailable(f) << fixed
             << setprecision(2) << f.price << "\n";
    }
    line();
}

void BookingSystem::showSeatMap(const Flight &f, const vector<int> &pending) const {
    cout << "\nSeat map for " << f.id << "  ([XX] = taken / selected)\n";
    for (int s = 1; s <= f.totalSeats; s++) {
        bool taken = seatTaken(f.id, s) || find(pending.begin(), pending.end(), s) != pending.end();
        if (taken)
            cout << "[XX]";
        else
            cout << "[" << setw(2) << setfill('0') << s << setfill(' ') << "]";
        int col = (s - 1) % SEATS_PER_ROW;
        if (col == SEATS_PER_ROW / 2 - 1) cout << "   ";  // aisle
        if (col == SEATS_PER_ROW - 1 || s == f.totalSeats) cout << "\n";
    }
}

void BookingSystem::printTicket(const Booking &b) const {
    const Flight *f = NULL;
    for (size_t i = 0; i < flights.size(); i++)
        if (flights[i].id == b.flightId) f = &flights[i];

    string category;
    double base = f ? f->price : b.fare;
    computeFare(base, b.age, category);

    cout << "\n+------------------------------------------------------+\n";
    cout << "|                   E-TICKET / BOARDING PASS           |\n";
    cout << "+------------------------------------------------------+\n";
    cout << "  PNR        : " << b.pnr << "\n";
    cout << "  Passenger  : " << b.name << " (age " << b.age << ", " << category << ")\n";
    cout << "  Flight     : " << b.flightId << "\n";
    if (f) {
        cout << "  Route      : " << f->from << " -> " << f->to << "\n";
        cout << "  Departure  : " << f->date << " at " << f->time << "\n";
    }
    cout << "  Seat       : " << b.seat << "\n";
    cout << "  Fare paid  : INR " << fixed << setprecision(2) << b.fare << "\n";
    cout << "+------------------------------------------------------+\n";
}

// ------------------------------- actions ------------------------------------
void BookingSystem::viewFlights() {
    cout << "\nAVAILABLE FLIGHTS\n";
    vector<const Flight *> all;
    for (size_t i = 0; i < flights.size(); i++) all.push_back(&flights[i]);
    printFlightTable(all);
}

void BookingSystem::searchFlights() {
    cout << "\nSEARCH FLIGHTS (leave a field blank to ignore it)\n";
    string from = toLower(readLine("  From city : "));
    string to = toLower(readLine("  To city   : "));
    string date = readLine("  Date (DD-MM-YYYY): ");

    vector<const Flight *> results;
    for (size_t i = 0; i < flights.size(); i++) {
        const Flight &f = flights[i];
        if (!from.empty() && toLower(f.from).find(from) == string::npos) continue;
        if (!to.empty() && toLower(f.to).find(to) == string::npos) continue;
        if (!date.empty() && f.date != date) continue;
        results.push_back(&f);
    }
    if (results.empty()) {
        cout << "\n  No flights match your search.\n";
        return;
    }
    cout << "\n" << results.size() << " flight(s) found:\n";
    printFlightTable(results);
}

void BookingSystem::bookTicket() {
    viewFlights();
    string id = readNonEmpty("Enter flight number to book (or type CANCEL to go back): ");
    if (toUpper(id) == "CANCEL") return;

    Flight *f = findFlight(id);
    if (!f) {
        cout << "  ! Flight not found.\n";
        return;
    }
    int avail = seatsAvailable(*f);
    if (avail <= 0) {
        cout << "  ! Sorry, flight " << f->id << " is fully booked.\n";
        return;
    }

    int maxPax = min(MAX_PASSENGERS_PER_BOOKING, avail);
    int n = readInt("Number of passengers (1-" + to_string(maxPax) + "): ", 1, maxPax);

    vector<Booking> pending;
    vector<int> pendingSeats;
    double total = 0.0;

    for (int i = 1; i <= n; i++) {
        cout << "\n--- Passenger " << i << " of " << n << " ---\n";
        Booking b;
        b.name = readNonEmpty("  Full name : ");
        b.age = readInt("  Age       : ", 0, 120);

        showSeatMap(*f, pendingSeats);
        while (true) {
            int seat = readInt("  Choose seat (1-" + to_string(f->totalSeats) + "): ", 1, f->totalSeats);
            if (seatTaken(f->id, seat) ||
                find(pendingSeats.begin(), pendingSeats.end(), seat) != pendingSeats.end()) {
                cout << "  ! Seat " << seat << " is already taken. Pick another.\n";
                continue;
            }
            b.seat = seat;
            break;
        }

        string category;
        b.fare = computeFare(f->price, b.age, category);
        b.flightId = f->id;
        cout << "  Fare category: " << category << " -> INR " << fixed << setprecision(2) << b.fare << "\n";

        pendingSeats.push_back(b.seat);
        total += b.fare;
        pending.push_back(b);
    }

    cout << "\n";
    line('=');
    cout << "BOOKING SUMMARY: " << f->id << " " << f->from << " -> " << f->to << " on " << f->date
         << " at " << f->time << "\n";
    for (size_t i = 0; i < pending.size(); i++)
        cout << "  " << (i + 1) << ". " << left << setw(22) << pending[i].name << " Seat "
             << setw(4) << pending[i].seat << " INR " << fixed << setprecision(2) << pending[i].fare << "\n";
    cout << "  TOTAL: INR " << fixed << setprecision(2) << total << "\n";
    line('=');

    if (!readYesNo("Confirm booking?")) {
        cout << "  Booking discarded.\n";
        return;
    }

    for (size_t i = 0; i < pending.size(); i++) {
        pending[i].pnr = generatePNR();
        bookings.push_back(pending[i]);
    }
    saveBookings();

    cout << "\n  Booking confirmed! Your ticket(s):\n";
    for (size_t i = 0; i < pending.size(); i++) printTicket(pending[i]);
}

void BookingSystem::cancelTicket() {
    string pnr = toUpper(readNonEmpty("Enter PNR to cancel: "));
    Booking *b = findBooking(pnr);
    if (!b) {
        cout << "  ! No booking found with PNR " << pnr << ".\n";
        return;
    }
    printTicket(*b);
    double refund = b->fare * REFUND_RATE;
    cout << "  Cancellation refund (" << static_cast<int>(REFUND_RATE * 100) << "%): INR " << fixed
         << setprecision(2) << refund << "\n";
    if (!readYesNo("Cancel this ticket?")) {
        cout << "  Cancellation aborted.\n";
        return;
    }
    for (size_t i = 0; i < bookings.size(); i++) {
        if (bookings[i].pnr == pnr) {
            bookings.erase(bookings.begin() + i);
            break;
        }
    }
    saveBookings();
    cout << "  Ticket " << pnr << " cancelled. INR " << fixed << setprecision(2) << refund
         << " will be refunded.\n";
}

void BookingSystem::viewBooking() {
    string pnr = toUpper(readNonEmpty("Enter PNR: "));
    Booking *b = findBooking(pnr);
    if (!b)
        cout << "  ! No booking found with PNR " << pnr << ".\n";
    else
        printTicket(*b);
}

void BookingSystem::viewAllBookings() {
    cout << "\nALL BOOKINGS\n";
    if (bookings.empty()) {
        cout << "  No bookings yet.\n";
        return;
    }
    line();
    cout << left << setw(9) << "PNR" << setw(9) << "Flight" << setw(22) << "Passenger" << setw(6)
         << "Age" << setw(7) << "Seat" << "Fare (INR)\n";
    line();
    for (size_t i = 0; i < bookings.size(); i++) {
        const Booking &b = bookings[i];
        cout << left << setw(9) << b.pnr << setw(9) << b.flightId << setw(22) << b.name << setw(6)
             << b.age << setw(7) << b.seat << fixed << setprecision(2) << b.fare << "\n";
    }
    line();
    cout << bookings.size() << " booking(s) total.\n";
}

void BookingSystem::adminAddFlight() {
    string pw = readLine("Admin password: ");
    if (pw != ADMIN_PASSWORD) {
        cout << "  ! Incorrect password. Access denied.\n";
        return;
    }
    cout << "\nADD NEW FLIGHT\n";

    Flight f;
    while (true) {
        f.id = toUpper(readNonEmpty("  Flight number (e.g. AI777): "));
        if (findFlight(f.id)) {
            cout << "  ! That flight number already exists.\n";
            continue;
        }
        break;
    }
    f.from = readNonEmpty("  From city : ");
    f.to = readNonEmpty("  To city   : ");
    if (toLower(f.from) == toLower(f.to)) {
        cout << "  ! Source and destination cannot be the same.\n";
        return;
    }
    while (true) {
        f.date = readLine("  Date (DD-MM-YYYY): ");
        if (validDate(f.date)) break;
        cout << "  ! Invalid date format.\n";
    }
    while (true) {
        f.time = readLine("  Departure time (HH:MM, 24h): ");
        if (validTime(f.time)) break;
        cout << "  ! Invalid time format.\n";
    }
    f.totalSeats = readInt("  Total seats (6-200): ", 6, 200);
    f.price = readPositiveDouble("  Base fare (INR): ");

    flights.push_back(f);
    saveFlights();
    cout << "  Flight " << f.id << " added successfully.\n";
}

void BookingSystem::run() {
    while (true) {
        printMenu();
        int choice = readInt("Enter your choice: ", 0, 7);
        switch (choice) {
            case 1: viewFlights(); break;
            case 2: searchFlights(); break;
            case 3: bookTicket(); break;
            case 4: cancelTicket(); break;
            case 5: viewBooking(); break;
            case 6: viewAllBookings(); break;
            case 7: adminAddFlight(); break;
            case 0:
                cout << "\nThank you for using the Flight Ticket Booking System. Safe travels!\n";
                return;
        }
        pauseForEnter();
    }
}

int main() {
    srand(static_cast<unsigned>(time(NULL)));
    BookingSystem system;
    system.run();
    return 0;
}

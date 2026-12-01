# ✈️ Flight Ticket Booking System

A terminal-based, menu-driven flight reservation simulator written in **C++** (using C standard library facilities). Book tickets, pick seats, cancel bookings and manage flights, all from the command line.

## Features

- **View & search flights** by origin, destination and/or date
- **Book tickets** for up to 5 passengers at once with an interactive seat map
- **Age-based fares** (conditional logic): infant 90% off, child 50% off, senior 20% off
- **Unique PNR** generated for every ticket, with an e-ticket printout
- **Cancel tickets** with an 80% refund calculation
- **Look up bookings** by PNR or list all bookings
- **Admin panel** (password protected) to add new flights
- **Persistent storage** in plain text files (`flights.txt`, `bookings.txt`), auto-created on first run
- Robust input validation (numbers, dates, times, duplicate seats/flights)

## Build & Run

Requires a C++11 compiler (g++, clang++, or MSVC).

```bash
git clone https://github.com/<your-username>/flight-booking-system.git
cd flight-booking-system
make          # builds ./flight_booking
./flight_booking
```

Without `make`:

```bash
g++ -std=c++11 -Wall -Wextra -O2 -o flight_booking src/main.cpp
./flight_booking
```

On Windows (MinGW): `g++ -std=c++11 -o flight_booking.exe src/main.cpp` then run `flight_booking.exe`.

## Menu

```
1. View all flights
2. Search flights
3. Book a ticket
4. Cancel a ticket
5. View booking by PNR
6. View all bookings
7. Admin: add a flight
0. Exit
```

The default admin password is `admin123` (change `ADMIN_PASSWORD` in `src/main.cpp`).

## Sample Session

```
Enter your choice: 3
Enter flight number to book: AI101
Number of passengers (1-5): 1
  Full name : Asha Rao
  Age       : 30
Seat map for AI101  ([XX] = taken / selected)
[01][02][03]   [04][05][06]
...
  Choose seat (1-60): 5
  Fare category: Adult -> INR 5200.00
Confirm booking? (y/n): y

+------------------------------------------------------+
|                   E-TICKET / BOARDING PASS           |
+------------------------------------------------------+
  PNR        : 6AAHVG
  Passenger  : Asha Rao (age 30, Adult)
  Flight     : AI101
  Route      : Mumbai -> Delhi
  Departure  : 15-12-2026 at 06:30
  Seat       : 5
  Fare paid  : INR 5200.00
+------------------------------------------------------+
```

## Project Structure

```
flight-booking-system/
├── src/main.cpp   # application source
├── Makefile
├── README.md
└── .gitignore
```

## Data Format

Pipe-delimited text files:

- `flights.txt`: `id|from|to|date|time|totalSeats|price`
- `bookings.txt`: `pnr|flightId|name|age|seat|fare`

## Possible Improvements

- Round-trip and connecting flights
- Time-based cancellation fees
- Hashed admin credentials
- Unit tests

## License

Choose a license (e.g. MIT) before publishing.

# 🛒 E-Commerce Inventory & Recommendation Engine

A full-stack project with a **C++ HTTP backend** and a **separate HTML/CSS/JS frontend**.

---

## 📂 Project Structure

```
ecommerce-project/
├── backend/
│   ├── server.cpp      ← C++ backend (HTTP server + all logic)
│   └── Makefile        ← Build script
├── frontend/
│   └── index.html      ← Complete frontend (HTML + CSS + JS)
└── README.md
```

---

## 🧠 Concepts Implemented

| Concept | CO | Implementation |
|---|---|---|
| OOP — Inheritance & Polymorphism | CO3 | `Product` base class → `Electronics`, `Clothing`, `Books`. Virtual `calculateDiscount()` |
| Hash Map — O(1) Lookup | CO4 | `unordered_map<string, Product*>` for instant product lookup by ID |
| Graph — BFS & DFS | CO5 | Bipartite user-product graph. BFS & DFS traversal for recommendations |

---

## 🚀 How to Run

### Prerequisites

| Tool | Install |
|---|---|
| `g++` (GCC 7+) | `sudo apt install g++` (Linux) / Xcode CLT (Mac) |
| A modern browser | Chrome, Firefox, Edge, Safari |

> **Windows users:** Use WSL2 (Windows Subsystem for Linux) or MinGW.

---

### Step 1 — Build & Start the C++ Backend

```bash
# 1. Open a terminal and go to the backend folder
cd backend

# 2. Compile the server
make

# 3. Run the server (keeps running — leave this terminal open)
./server
```

You should see:

```
======================================
 E-Commerce Backend running on :8080
======================================
 Routes:
  GET  /api/products
  GET  /api/products/:id
  GET  /api/products/category/:cat
  POST /api/purchase
  GET  /api/recommend/:user/BFS|DFS
  GET  /api/users
  GET  /api/graph
======================================
```

> The server runs on **http://localhost:8080**

---

### Step 2 — Open the Frontend

Open a **new terminal** (keep the server running in the first one):

```bash
# Option A: just open the file directly in your browser
open frontend/index.html          # macOS
xdg-open frontend/index.html     # Linux
start frontend/index.html        # Windows

# Option B: use a simple HTTP server (avoids any CORS issues)
cd frontend
python3 -m http.server 3000
# Then open http://localhost:3000 in your browser
```

---

### Step 3 — Use the Application

| Page | What it does |
|---|---|
| **Dashboard** | Overview stats + full product grid with category filter |
| **Catalog** | Browse all products by category |
| **Hash Lookup** | Type a Product ID → O(1) hash map lookup from C++ backend |
| **Recommendations** | Pick a user + algorithm (BFS/DFS) → graph-based recommendations |
| **Graph View** | Visual bipartite graph of users ↔ products |
| **Purchase** | Submit a purchase → reduces stock in C++, updates the graph |
| **Users** | View all users and their purchase history |

---

## 🔌 API Endpoints

All endpoints return JSON. CORS is enabled (any origin).

### `GET /api/products`
Returns all products.

### `GET /api/products/:id`
O(1) hash map lookup by product ID.
```
GET /api/products/E001
```

### `GET /api/products/category/:category`
Filter by category: `Electronics`, `Clothing`, or `Books`.
```
GET /api/products/category/Electronics
```

### `POST /api/purchase`
Purchase a product. Reduces stock, updates recommendation graph.
```json
Body: { "user": "Alice", "productId": "E001", "qty": 1 }
```

### `GET /api/recommend/:user/:algorithm`
Get recommendations using BFS or DFS graph traversal.
```
GET /api/recommend/Alice/BFS
GET /api/recommend/Bob/DFS
```

### `GET /api/users`
List all users and their purchase history.

### `GET /api/graph`
Full bipartite graph data (nodes + edges) for visualization.

---

## 🛍️ Seeded Data

### Products

| ID   | Name                      | Type        | Price    | Discount |
|------|---------------------------|-------------|----------|----------|
| E001 | Samsung Galaxy S24        | Electronics | $899.99  | 10%      |
| E002 | Apple MacBook Air M3      | Electronics | $1299.99 | 10%      |
| E003 | Sony WH-1000XM5 Headphones| Electronics | $349.99  | 10%      |
| E004 | Dell XPS 15 Laptop        | Electronics | $1099.99 | 10%      |
| C001 | Levi's 501 Jeans          | Clothing    | $59.99   | 20%      |
| C002 | Nike Air Jordan Hoodie    | Clothing    | $89.99   | 20%      |
| C003 | Zara Oversized Blazer     | Clothing    | $129.99  | 20%      |
| B001 | Clean Code                | Books       | $34.99   | 5%       |
| B002 | Introduction to Algorithms| Books       | $79.99   | 5%       |
| B003 | The Pragmatic Programmer  | Books       | $44.99   | 5%       |
| B004 | Design Patterns           | Books       | $49.99   | 5%       |

### Users & Purchases (pre-seeded graph)

| User    | Purchased             |
|---------|-----------------------|
| Alice   | E001, E003, B001      |
| Bob     | E001, C001, B002      |
| Charlie | E002, E003, B003      |
| Diana   | B001, B002, C002      |
| Eve     | E002, C001, C002      |
| Frank   | E004, B004, C003      |

---

## ⚙️ Makefile Commands

```bash
make          # Compile server.cpp -> ./server
make run      # Compile + run
make clean    # Remove compiled binary
```

---

## 🐛 Troubleshooting

**"Cannot reach backend" shown in browser**
→ Make sure `./server` is running in the backend folder.

**Port 8080 already in use**
```bash
lsof -i :8080         # Find who is using it
kill -9 <PID>         # Kill that process
./server              # Try again
```

**Compile error on older GCC**
```bash
g++ --version         # Must be 7+
sudo apt install g++  # Update on Ubuntu/Debian
```

**CORS issues when opening index.html directly**
```bash
cd frontend
python3 -m http.server 3000
# Visit http://localhost:3000
```

---

## 📖 Class Hierarchy (CO3)

```
Product  (abstract)
  ├── Electronics  — calculateDiscount() = 10%
  ├── Clothing     — calculateDiscount() = 20%
  └── Books        — calculateDiscount() = 5%
```

## 🗺️ Graph Structure (CO5)

```
Users ──── purchase edges ──── Products

Alice ────── E001 (Galaxy S24)
       ╲──── E003 (Headphones)
        ╲─── B001 (Clean Code)

Bob ──────── E001 (Galaxy S24)   ← shared with Alice → recommendation!
       ╲──── C001 (Jeans)
        ╲─── B002 (Algorithms)
```

BFS/DFS starts from target user → finds shared products → discovers similar users → recommends their purchases.

---

*Built with C++17 · Raw POSIX sockets · Vanilla HTML/CSS/JS*

/*
 * =====================================================================
 *  E-Commerce Inventory & Recommendation Engine — C++ Backend Server
 * =====================================================================
 *  CO3 : OOP  — Product (base) -> Electronics, Clothing, Books
 *  CO4 : Hash — unordered_map<string,Product*> for O(1) lookup
 *  CO5 : Graph— Bipartite user-product graph; BFS & DFS recommender
 *
 *  HTTP layer: raw POSIX sockets, no third-party libs needed.
 *  Routes (all JSON):
 *    GET  /api/products              – list all products
 *    GET  /api/products/:id          – O(1) hash lookup
 *    GET  /api/products/category/:c  – filter by category
 *    POST /api/purchase              – buy a product (body: user,pid,qty)
 *    GET  /api/recommend/:user/:algo – BFS or DFS recommendations
 *    GET  /api/users                 – list all users + purchase history
 *    GET  /api/graph                 – full adjacency list for graph view
 * =====================================================================
 */

#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <set>
#include <queue>
#include <algorithm>
#include <iomanip>
#include <stdexcept>
#include <cstring>
#include <thread>
#include <mutex>

// POSIX socket headers
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

using namespace std;
mutex g_mutex;

// ─────────────────────────────────────────────
// CO3: OOP — Product hierarchy
// ─────────────────────────────────────────────

class Product {
protected:
    string id, name, category;
    double price;
    int    stock;
public:
    Product(string i,string n,double p,int s,string c)
        : id(i),name(n),category(c),price(p),stock(s) {}
    virtual ~Product() {}

    virtual double calculateDiscount() const = 0;   // polymorphism
    virtual string getType()           const = 0;
    virtual string extraJSON()         const = 0;

    string getId()       const { return id; }
    string getName()     const { return name; }
    string getCategory() const { return category; }
    double getPrice()    const { return price; }
    int    getStock()    const { return stock; }

    double finalPrice()  const {
        return price * (1.0 - calculateDiscount() / 100.0);
    }

    bool reduceStock(int qty) {
        if (qty > stock) return false;
        stock -= qty;
        return true;
    }

    // Serialize to JSON
    string toJSON() const {
        ostringstream o;
        o << fixed << setprecision(2);
        o << "{"
          << "\"id\":\""       << id            << "\","
          << "\"name\":\""     << name          << "\","
          << "\"type\":\""     << getType()     << "\","
          << "\"category\":\"" << category      << "\","
          << "\"price\":"      << price         << ","
          << "\"discount\":"   << calculateDiscount() << ","
          << "\"finalPrice\":" << finalPrice()  << ","
          << "\"stock\":"      << stock         << ","
          << extraJSON()
          << "}";
        return o.str();
    }
};

class Electronics : public Product {
    string brand; int warrantyMonths;
public:
    Electronics(string id,string n,double p,int s,string b,int w)
        : Product(id,n,p,s,"Electronics"), brand(b), warrantyMonths(w) {}
    double calculateDiscount() const override { return 10.0; }
    string getType()           const override { return "Electronics"; }
    string extraJSON()         const override {
        return "\"brand\":\""+brand+"\",\"warrantyMonths\":"+to_string(warrantyMonths);
    }
};

class Clothing : public Product {
    string size, fabric;
public:
    Clothing(string id,string n,double p,int s,string sz,string fab)
        : Product(id,n,p,s,"Clothing"), size(sz), fabric(fab) {}
    double calculateDiscount() const override { return 20.0; }
    string getType()           const override { return "Clothing"; }
    string extraJSON()         const override {
        return "\"size\":\""+size+"\",\"fabric\":\""+fabric+"\"";
    }
};

class Books : public Product {
    string author, isbn;
public:
    Books(string id,string n,double p,int s,string a,string i)
        : Product(id,n,p,s,"Books"), author(a), isbn(i) {}
    double calculateDiscount() const override { return 5.0; }
    string getType()           const override { return "Books"; }
    string extraJSON()         const override {
        return "\"author\":\""+author+"\",\"isbn\":\""+isbn+"\"";
    }
};

// ─────────────────────────────────────────────
// CO4: Hash Map Catalog — O(1) lookup
// ─────────────────────────────────────────────

class ProductCatalog {
    unordered_map<string, Product*> table;
public:
    void add(Product* p) { table[p->getId()] = p; }

    Product* find(const string& id) {           // O(1) average
        auto it = table.find(id);
        return it == table.end() ? nullptr : it->second;
    }

    vector<Product*> all() const {
        vector<Product*> v;
        for (auto& [k,p] : table) v.push_back(p);
        return v;
    }

    vector<Product*> byCategory(const string& cat) const {
        vector<Product*> v;
        for (auto& [k,p] : table)
            if (p->getCategory() == cat) v.push_back(p);
        return v;
    }

    ~ProductCatalog() { for (auto& [k,p] : table) delete p; }
};

// ─────────────────────────────────────────────
// CO5: Bipartite Graph + BFS / DFS Recommender
// ─────────────────────────────────────────────

class RecommendationGraph {
    unordered_map<string, vector<string>> userToProd;   // user -> [prodIds]
    unordered_map<string, vector<string>> prodToUser;   // prod  -> [userIds]
public:
    void addPurchase(const string& user, const string& pid) {
        if (find(userToProd[user].begin(), userToProd[user].end(), pid)
                == userToProd[user].end())
            userToProd[user].push_back(pid);
        if (find(prodToUser[pid].begin(), prodToUser[pid].end(), user)
                == prodToUser[pid].end())
            prodToUser[pid].push_back(user);
    }

    // BFS: queue-based traversal
    vector<string> recommendBFS(const string& target) const {
        if (!userToProd.count(target)) return {};
        set<string> owned(userToProd.at(target).begin(), userToProd.at(target).end());
        set<string> visitedUsers = {target};
        set<string> recs;
        queue<string> q;
        for (auto& p : owned) q.push(p);

        while (!q.empty()) {
            string pid = q.front(); q.pop();
            if (!prodToUser.count(pid)) continue;
            for (auto& u : prodToUser.at(pid)) {
                if (visitedUsers.count(u)) continue;
                visitedUsers.insert(u);
                if (!userToProd.count(u)) continue;
                for (auto& p : userToProd.at(u))
                    if (!owned.count(p)) recs.insert(p);
            }
        }
        return {recs.begin(), recs.end()};
    }

    // DFS: recursive traversal
    void dfs(const string& u, set<string>& visited,
             const set<string>& owned, set<string>& recs) const {
        if (!userToProd.count(u)) return;
        for (auto& pid : userToProd.at(u)) {
            if (!owned.count(pid)) recs.insert(pid);
            if (!prodToUser.count(pid)) continue;
            for (auto& nu : prodToUser.at(pid)) {
                if (!visited.count(nu)) {
                    visited.insert(nu);
                    dfs(nu, visited, owned, recs);
                }
            }
        }
    }

    vector<string> recommendDFS(const string& target) const {
        if (!userToProd.count(target)) return {};
        set<string> owned(userToProd.at(target).begin(), userToProd.at(target).end());
        set<string> visited = {target}, recs;
        dfs(target, visited, owned, recs);
        return {recs.begin(), recs.end()};
    }

    const unordered_map<string,vector<string>>& getUserMap() const { return userToProd; }
    const unordered_map<string,vector<string>>& getProdMap() const { return prodToUser; }

    vector<string> getPurchases(const string& user) const {
        if (!userToProd.count(user)) return {};
        return userToProd.at(user);
    }
};

// ─────────────────────────────────────────────
// Global state
// ─────────────────────────────────────────────

ProductCatalog    catalog;
RecommendationGraph graph;

void seedData() {
    catalog.add(new Electronics("E001","Samsung Galaxy S24",      899.99, 50,"Samsung",12));
    catalog.add(new Electronics("E002","Apple MacBook Air M3",   1299.99, 30,"Apple",  12));
    catalog.add(new Electronics("E003","Sony WH-1000XM5",         349.99, 75,"Sony",    6));
    catalog.add(new Electronics("E004","Dell XPS 15 Laptop",     1099.99, 20,"Dell",   12));
    catalog.add(new Clothing   ("C001","Levi's 501 Jeans",         59.99,200,"32x32","Denim"));
    catalog.add(new Clothing   ("C002","Nike Air Jordan Hoodie",   89.99,150,"L",    "Cotton"));
    catalog.add(new Clothing   ("C003","Zara Oversized Blazer",   129.99, 80,"M",    "Polyester"));
    catalog.add(new Books      ("B001","Clean Code",               34.99,100,"Robert C. Martin","978-0132350884"));
    catalog.add(new Books      ("B002","Introduction to Algorithms",79.99,60,"CLRS",            "978-0262033848"));
    catalog.add(new Books      ("B003","The Pragmatic Programmer", 44.99, 80,"Hunt & Thomas",   "978-0135957059"));
    catalog.add(new Books      ("B004","Design Patterns",          49.99, 70,"Gang of Four",    "978-0201633610"));

    // Seed purchase graph
    for (auto& [u,ps] : unordered_map<string,vector<string>>{
        {"Alice",   {"E001","E003","B001"}},
        {"Bob",     {"E001","C001","B002"}},
        {"Charlie", {"E002","E003","B003"}},
        {"Diana",   {"B001","B002","C002"}},
        {"Eve",     {"E002","C001","C002"}},
        {"Frank",   {"E004","B004","C003"}},
    })
        for (auto& p : ps) graph.addPurchase(u, p);
}

// ─────────────────────────────────────────────
// Tiny HTTP helpers
// ─────────────────────────────────────────────

string jsonResponse(const string& body, int code=200) {
    string status = (code==200)?"200 OK":(code==404)?"404 Not Found":"400 Bad Request";
    ostringstream r;
    r << "HTTP/1.1 " << status << "\r\n"
      << "Content-Type: application/json\r\n"
      << "Access-Control-Allow-Origin: *\r\n"
      << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
      << "Access-Control-Allow-Headers: Content-Type\r\n"
      << "Content-Length: " << body.size() << "\r\n"
      << "Connection: close\r\n\r\n"
      << body;
    return r.str();
}

string optionsResponse() {
    return "HTTP/1.1 204 No Content\r\n"
           "Access-Control-Allow-Origin: *\r\n"
           "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
           "Access-Control-Allow-Headers: Content-Type\r\n"
           "Content-Length: 0\r\n"
           "Connection: close\r\n\r\n";
}

string vecToJSON(const vector<string>& v) {
    string r = "[";
    for (size_t i=0;i<v.size();i++) { if(i) r+=","; r+="\""+v[i]+"\""; }
    return r + "]";
}

// Extract JSON string field: {"key":"value"} -> value
string jsonField(const string& body, const string& key) {
    string search = "\"" + key + "\":\"";
    size_t pos = body.find(search);
    if (pos == string::npos) return "";
    pos += search.size();
    size_t end = body.find('"', pos);
    return body.substr(pos, end-pos);
}

string jsonFieldNum(const string& body, const string& key) {
    string search = "\"" + key + "\":";
    size_t pos = body.find(search);
    if (pos == string::npos) return "1";
    pos += search.size();
    size_t end = body.find_first_of(",}", pos);
    return body.substr(pos, end-pos);
}

// ─────────────────────────────────────────────
// Route handlers
// ─────────────────────────────────────────────

string handleGetProducts() {
    auto all = catalog.all();
    string r = "[";
    for (size_t i=0;i<all.size();i++) { if(i) r+=","; r+=all[i]->toJSON(); }
    return jsonResponse(r+"]");
}

string handleGetProduct(const string& id) {
    Product* p = catalog.find(id);
    if (!p) return jsonResponse("{\"error\":\"Product not found\"}", 404);
    return jsonResponse(p->toJSON());
}

string handleGetByCategory(const string& cat) {
    auto list = catalog.byCategory(cat);
    string r = "[";
    for (size_t i=0;i<list.size();i++) { if(i) r+=","; r+=list[i]->toJSON(); }
    return jsonResponse(r+"]");
}

string handlePurchase(const string& body) {
    string user = jsonField(body,"user");
    string pid  = jsonField(body,"productId");
    int    qty  = stoi(jsonFieldNum(body,"qty"));

    if (user.empty()||pid.empty()) return jsonResponse("{\"error\":\"Missing fields\"}",400);

    lock_guard<mutex> lk(g_mutex);
    Product* p = catalog.find(pid);
    if (!p) return jsonResponse("{\"error\":\"Product not found\"}",404);
    if (!p->reduceStock(qty))
        return jsonResponse("{\"error\":\"Insufficient stock\"}",400);

    graph.addPurchase(user, pid);

    ostringstream o;
    o << fixed << setprecision(2);
    o << "{\"success\":true,"
      << "\"message\":\"Purchase successful\","
      << "\"product\":"  << p->toJSON()   << ","
      << "\"qty\":"      << qty           << ","
      << "\"total\":"    << p->finalPrice()*qty << "}";
    return jsonResponse(o.str());
}

string handleRecommend(const string& user, const string& algo) {
    vector<string> recs;
    if (algo == "DFS") recs = graph.recommendDFS(user);
    else               recs = graph.recommendBFS(user);

    auto purchased = graph.getPurchases(user);

    string r = "{\"user\":\""+user+"\",\"algorithm\":\""+algo+"\","
               "\"purchased\":"+vecToJSON(purchased)+","
               "\"recommendations\":[";
    for (size_t i=0;i<recs.size();i++) {
        if(i) r+=",";
        Product* p = catalog.find(recs[i]);
        if (p) r += p->toJSON();
    }
    r += "]}";
    return jsonResponse(r);
}

string handleUsers() {
    auto& um = graph.getUserMap();
    string r = "[";
    bool first = true;
    for (auto& [u,ps] : um) {
        if (!first) r += ",";
        first = false;
        r += "{\"user\":\""+u+"\",\"purchases\":"+vecToJSON(ps)+"}";
    }
    return jsonResponse(r+"]");
}

string handleGraph() {
    auto& um = graph.getUserMap();
    string r = "{\"userNodes\":[";
    bool f = true;
    for (auto& [u,ps] : um) {
        if (!f) r += ",";
        f = false;
        r += "\""+u+"\"";
        (void)ps;
    }
    r += "],\"productNodes\":[";
    auto all = catalog.all();
    for (size_t i=0;i<all.size();i++) { if(i) r+=","; r+=all[i]->toJSON(); }
    r += "],\"edges\":[";
    f = true;
    for (auto& [u,ps] : um) {
        for (auto& p : ps) {
            if (!f) r += ",";
            f = false;
            r += "{\"from\":\""+u+"\",\"to\":\""+p+"\"}";
        }
    }
    r += "]}";
    return jsonResponse(r);
}

// ─────────────────────────────────────────────
// Request dispatcher
// ─────────────────────────────────────────────

string dispatch(const string& method, const string& path, const string& body) {
    // OPTIONS preflight
    if (method == "OPTIONS") return optionsResponse();

    // GET /api/products
    if (method=="GET" && path=="/api/products")
        return handleGetProducts();

    // GET /api/products/category/:cat
    if (method=="GET" && path.find("/api/products/category/")==0) {
        string cat = path.substr(23);
        return handleGetByCategory(cat);
    }

    // GET /api/products/:id
    if (method=="GET" && path.find("/api/products/")==0) {
        string id = path.substr(14);
        return handleGetProduct(id);
    }

    // POST /api/purchase
    if (method=="POST" && path=="/api/purchase")
        return handlePurchase(body);

    // GET /api/recommend/:user/:algo
    if (method=="GET" && path.find("/api/recommend/")==0) {
        string rest = path.substr(15);
        size_t sl = rest.find('/');
        if (sl==string::npos) return jsonResponse("{\"error\":\"Bad route\"}",400);
        string user = rest.substr(0,sl);
        string algo = rest.substr(sl+1);
        return handleRecommend(user, algo);
    }

    // GET /api/users
    if (method=="GET" && path=="/api/users")
        return handleUsers();

    // GET /api/graph
    if (method=="GET" && path=="/api/graph")
        return handleGraph();

    return jsonResponse("{\"error\":\"Not found\"}",404);
}

// ─────────────────────────────────────────────
// HTTP connection handler (per thread)
// ─────────────────────────────────────────────

void handleConnection(int clientFd) {
    char buf[8192] = {};
    ssize_t n = recv(clientFd, buf, sizeof(buf)-1, 0);
    if (n <= 0) { close(clientFd); return; }

    string req(buf, n);
    istringstream ss(req);
    string method, path, version;
    ss >> method >> path >> version;

    // Extract body (after \r\n\r\n)
    string body;
    size_t bodyPos = req.find("\r\n\r\n");
    if (bodyPos != string::npos) body = req.substr(bodyPos+4);

    string response = dispatch(method, path, body);
    send(clientFd, response.c_str(), response.size(), 0);
    close(clientFd);
}

// ─────────────────────────────────────────────
// main — start TCP server on port 8080
// ─────────────────────────────────────────────

int main() {
    seedData();

    int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(8080);

    if (bind(serverFd,(sockaddr*)&addr,sizeof(addr)) < 0) {
        cerr << "Bind failed\n"; return 1;
    }
    listen(serverFd, 32);

    cout << "======================================\n";
    cout << " E-Commerce Backend running on :8080  \n";
    cout << "======================================\n";
    cout << " Routes:\n";
    cout << "  GET  /api/products\n";
    cout << "  GET  /api/products/:id\n";
    cout << "  GET  /api/products/category/:cat\n";
    cout << "  POST /api/purchase\n";
    cout << "  GET  /api/recommend/:user/BFS|DFS\n";
    cout << "  GET  /api/users\n";
    cout << "  GET  /api/graph\n";
    cout << "======================================\n";

    while (true) {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientFd = accept(serverFd,(sockaddr*)&clientAddr,&clientLen);
        if (clientFd < 0) continue;
        thread(handleConnection, clientFd).detach();
    }
    close(serverFd);
    return 0;
}

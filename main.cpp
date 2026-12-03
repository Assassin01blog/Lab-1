#include <iostream>
#include <string>
#include <unordered_map>
#include <sstream>//нужен для stringstream
#include <vector>
#include <fstream>
#include <iomanip>//Нужен для fixed(отключает научную запись с e) и setprecision(2) точностьпосле запятой 2 знака
#include <random>
#include <chrono>
#include <algorithm>

using namespace std;

template <typename T>
class Stack
{
private:
    struct Node
    {
        T data;
        Node *next;
        Node(T val, Node *n)
        {
            data = val;
            next = n;
        }
    };
    Node *head =nullptr;
    size_t stakSize = 0;
public:
    ~Stack()
    {
        while(!Pust())
        {
            pop();
        }
    }
//Очистка списка
    void pop()
    {
        if (Pust())
        {
            return;
        }
        Node *temp =head;
        head=head->next;
        delete temp;
        stakSize--;
    }
//проверяю на наличие данных в моём списке
    bool Pust() const
    {
        return head == nullptr;
    }
//создание нового объекта в списке и выделение под него память
    void push(T val)
    {
        head = new Node(val, head);
        stakSize++;
    }
//Размер списка
    size_t size() const
    {
        return stakSize;
    }  
//проверка кто сейчас на самом верху списка
    T top() const
    {
        return head->data;
    }

};

struct Event
{
    string action;
    string username;
    long long lineNum;
    bool hasTime = false;
    long long timeall;
};

struct Session
{
    long long lineNum;
    bool hasTime = false;
    long long timestamp;
};

//Под время, сколько сейчас открыто, пиковая активность и номер пиковой активности
long long nowopen = 0;
long long peakActive = 0;
string peakMoment = "none";
long long totalSumtime = 0;
long long timeCout=0;


//подведение итогов
long long completedSessions = 0;
long long totalLines = 0;

//Словарь стеков для итеративной версии
unordered_map<string, Stack<Session>> userStack;

void processLog(const vector<Event>& events, ofstream &out)
{
    for (size_t i =0; i<events.size();i++)
    {
        const Event& ev = events[i];
        if (ev.action == "LOGIN")
        {
            userStack[ev.username].push({ev.lineNum, ev.hasTime, ev.timeall});//обращаемся к словарю и записываем в голову стека её значения, а заодно записываем номер когда это произошло 
            nowopen++;
            if (nowopen>peakActive)
            {
                peakActive=nowopen;
                peakMoment = ev.hasTime ? to_string(ev.timeall):("line_"+to_string(ev.lineNum));//проверяю есть ли время, если есть то записывает значение текста, если нет то строка приписывает слово line_ и берёт
            }
        }
        else if(ev.action =="LOGOUT")
        {
            if(userStack[ev.username].Pust())
            {
                out<<"ERROR "<<ev.lineNum<<" logout_without_login\n";
            }
            else
            {
                Session startInfo = userStack[ev.username].top();
                userStack[ev.username].pop();
                completedSessions++;
                nowopen--;
                if (startInfo.hasTime&&ev.hasTime&&ev.timeall>=startInfo.timestamp)
                {
                    totalSumtime+=(ev.timeall-startInfo.timestamp);
                    timeCout++;
                }
            }
            
        }
    }
}

void resetGlobals() {
    nowopen = 0;
    peakActive = 0;
    peakMoment = "none";
    totalSumtime = 0;
    timeCout = 0;
    completedSessions = 0;
    totalLines = 0;
    userStack.clear();
}
vector<Event> generateEvents(int n) {
    vector<Event> events;
    events.reserve(n);
    mt19937 gen(42);
    uniform_int_distribution<> dis(1, 100);
    for (int i = 0; i < n; ++i) {
        Event ev;
        int r = dis(gen);
        if (r <= 50) {
            ev.action = "LOGIN";
        } else {
            ev.action = "LOGOUT";
        }
        ev.username = "user_" + to_string(dis(gen));
        ev.lineNum = i + 1;
        ev.hasTime = false;
        ev.timeall = 0;
        events.push_back(ev);
    }
    return events;
}
long long runOneIteration(const vector<Event>& events) {
    resetGlobals();
    ofstream nullStream; // Фиктивный поток, чтобы не писать на диск
    processLog(events, nullStream);
    return completedSessions + peakActive + timeCout;
}
void runBenchmark() {
    vector<int> sizes = {2000, 4000, 8000, 16000, 32000, 64000};
    int warmupCount = 3;
    int repeatCount = 7;

    cout << "Протокол измерений: размер, медиана (мс), мин (мс), макс (мс), контрольная сумма\n";
    cout << "-------------------------------------------------------------------------------\n";

    for (int n : sizes) {
        vector<Event> events = generateEvents(n);
        
        // Прогрев
        for (int w = 0; w < warmupCount; ++w) {
            runOneIteration(events);
        }
        
        // Замеры
        vector<double> times;
        long long checksum = 0;
        for (int r = 0; r < repeatCount; ++r) {
            auto start = chrono::steady_clock::now();
            checksum = runOneIteration(events);
            auto end = chrono::steady_clock::now();
            times.push_back(chrono::duration<double, milli>(end - start).count());
        }
        
        sort(times.begin(), times.end());
        double median = times[repeatCount / 2];
        double minTime = times.front();
        double maxTime = times.back();
        
        cout << fixed << setprecision(3);
        cout << setw(6) << n << " | " << setw(10) << median << " | " 
             << setw(10) << minTime << " | " << setw(10) << maxTime << " | " << checksum << "\n";
    }
}


int main(int argc, char *argv[])
{
    // Если передан флаг --bench, запускаем замеры
    if (argc >= 2 && string(argv[1]) == "--bench") {
        runBenchmark();
        return 0;
    }

    // Иначе — ваш старый режим работы с файлами
    if (argc < 3)
    {
        cerr << "ERROR argc = " << argc << endl;
        return 10;
    }
    ifstream fin(argv[1]);
    ofstream fout(argv[2]);
    if (!fin.is_open() || !fout.is_open())
    {
        cerr << "ERROR open_file " << argv[1] << "/" << argv[2] << endl;
        return 10;
    }
    ios_base::sync_with_stdio(false);
    cin.tie(NULL);
    
    setlocale(LC_ALL, "RU");   
    
    vector<Event> events;
    string line;
    long long lineCounter = 0;
    int fileTimeMode = -1;

    while(getline(fin, line))
    {
        lineCounter++;
        if(!line.empty() && line.back() == '\r') line.pop_back();
        if(line.empty()) continue;
        
        stringstream ss(line);
        string action, username;
        if (!(ss >> action >> username))
        {
            fout << "ERROR " << lineCounter << " bad_event\n";
            continue;
        }
        if(action != "LOGIN" && action != "LOGOUT")
        {
            fout << "ERROR " << lineCounter << " bad_event\n";
            continue;
        }
        
        bool hasTime = false;
        long long timeall = 0;
        string timeStr;
        if (ss >> timeStr)
        {
            string extra;
            if (ss >> extra)
            {
                fout << "ERROR " << lineCounter << " bad_event\n";
                continue;
            }
            try
            {
                size_t pos = 0;
                timeall = stoll(timeStr, &pos);
                if(pos != timeStr.size() || timeall < 0)
                {
                    fout << "ERROR " << lineCounter << " bad_event\n";
                    continue;
                }
                hasTime = true;
            }
            catch(...)
            {
                fout << "ERROR " << lineCounter << " bad_event\n";
                continue;
            }
        }
        
        int curentMode = hasTime ? 1 : 0;
        if (fileTimeMode == -1) fileTimeMode = curentMode;
        else if (fileTimeMode != curentMode)
        {
            fout << "ERROR " << lineCounter << " bad_event\n";
            continue;
        }
        events.push_back({action, username, lineCounter, hasTime, timeall});
    }   
    
    totalLines = lineCounter;
    processLog(events, fout);
    
    // Закрываем незавершенные сессии
    vector<string> unclosedUser;
    for (auto &pair : userStack)
    {
        if(!pair.second.Pust()) unclosedUser.push_back(pair.first);
    }
    for(size_t i = 0; i < unclosedUser.size(); i++)
    {
        for(size_t j = i + 1; j < unclosedUser.size(); j++)
        {
            if (unclosedUser[i] > unclosedUser[j]) swap(unclosedUser[i], unclosedUser[j]);
        }
    }
    for(const string &user : unclosedUser)
    {
        while(!userStack[user].Pust())
        {
            fout << "ERROR " << userStack[user].top().lineNum << " session_not_closed\n";
            userStack[user].pop();
        }
    }
    fout << "SESSIONS " << completedSessions << "\n";
    if(fileTimeMode == 1)
    {
        fout << "PEAK " << peakActive << " at " << peakMoment << endl;
    }
    if (fileTimeMode == 1 && timeCout > 0)
    {
        double avgDuration = static_cast<double>(totalSumtime) / timeCout;
        fout << "AVG_DURATION " << fixed << setprecision(2) << avgDuration << endl;
    }
    return 0;
}

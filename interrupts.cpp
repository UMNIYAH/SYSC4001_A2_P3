/**
 *
 * @file interrupts.cpp
 * @author Sasisekhar Govind
 *
 */

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <string>
#include <algorithm>

// Data structures
struct Partition {
    int number;
    int size;
    int used_size;
    std::string name;
};
struct PCB {
    int pid;
    std::string program_name;
    int partition_number;
    int size;
    std::string state;
};

// Global variables
Partition partitions[6] = {
    {1, 40, 0, "free"},
    {2, 25, 0, "free"},
    {3, 15, 0, "free"},
    {4, 10, 0, "free"},
    {5, 8, 0, "free"},
    {6, 2, 0, "free"}
};
std::vector<PCB> pcb_table;
std::map<std::string, int> external_files;
int current_time = 0;

// Helper functions
void log_system_status(int time, const std::string& trace_line) {
    std::ofstream ofs("output_files/system_status.txt", std::ios::app);
    ofs << "time: " << time << "; current trace: " << trace_line << "\n";
    ofs << "+------------------------------------------------------+\n";
    ofs << "| PID | Program Name | Partition | Size | State        |\n";
    ofs << "+------------------------------------------------------+\n";
    for(auto& p : pcb_table) {
        ofs << "| " << p.pid << "   | " << p.program_name << " | " 
            << p.partition_number << " | " << p.size << " | " << p.state << " |\n";
    }
    ofs << "+------------------------------------------------------+\n\n";
    ofs.close();
}

std::pair<std::string, std::string> parse_trace(const std::string& line) {
    auto pos = line.find(',');
    std::string activity = line.substr(0, pos);
    std::string duration_or_name = line.substr(pos + 1);
    duration_or_name.erase(0, duration_or_name.find_first_not_of(" \t"));
    return {activity, duration_or_name};
}

// Main
int main(int argc, char** argv) {

    pcb_table.push_back({0, "init", 6, 1, "running"});
    partitions[5].used_size = 1;
    partitions[5].name = "init";

    std::ifstream ef("external_files.txt");
    std::string line;
    while (std::getline(ef, line)) {
        auto pos = line.find(',');
        std::string name = line.substr(0, pos);
        int size = std::stoi(line.substr(pos + 1));
        external_files[name] = size;
    }
    ef.close();

    std::ifstream trace_file("trace.txt");
    std::ofstream exec_file("output_files/execution.txt");

    bool is_child = false;

    while (std::getline(trace_file, line)) {
        auto [activity, dur_or_name] = parse_trace(line);
        if(activity == "IF_CHILD") { is_child = true; continue; }
        if(activity == "IF_PARENT") { is_child = false; continue; }
        if(activity == "ENDIF") { is_child = false; continue; }
        if(is_child && activity == "IF_PARENT") continue;
        if(!is_child && activity == "IF_CHILD") continue;


        if(activity == "CPU") {
            int duration = std::stoi(dur_or_name);
            exec_file << current_time << ", " << duration << ", CPU burst\n";
            current_time += duration;
        } else if(activity == "SYSCALL" || activity == "END_IO") {
            int duration = std::stoi(dur_or_name);
            exec_file << current_time << ", 1, switch to kernel mode\n";
            exec_file << current_time+1 << ", " << duration << ", context saved\n";
            current_time += 1 + duration;
            exec_file << current_time << ", 1, ISR executed\n";
            current_time += 1;
            exec_file << current_time << ", 1, IRET\n";
            current_time += 1;

        } else if(activity == "FORK") {
            int duration = std::stoi(dur_or_name);
            PCB parent = pcb_table.back();
            int new_pid = pcb_table.size();
            PCB child = parent;
            child.pid = new_pid;
            child.state = "running";
            pcb_table.push_back(child);

            pcb_table[pcb_table.size()-2].state = "waiting";

            exec_file << current_time << ", " << duration << ", FORK executed\n";
            current_time += duration;

            log_system_status(current_time, "FORK, " + std::to_string(duration));

        } else if(activity.find("EXEC") != std::string::npos) {
            std::string prog_name = dur_or_name;
            int size_MB = external_files[prog_name];

            int partition_idx = -1;
            for(int i=0;i<6;i++){
                if(partitions[i].size - partitions[i].used_size >= size_MB) {
                    partition_idx = i;
                    break;
                }
            }
            if(partition_idx == -1){
                std::cerr << "No partition available for " << prog_name << "\n";
                continue;
            }

            partitions[partition_idx].used_size = size_MB;
            partitions[partition_idx].name = prog_name;

            PCB &running = pcb_table.back();
            running.program_name = prog_name;
            running.partition_number = partition_idx+1;
            running.size = size_MB;
            running.state = "running";

            int load_time = size_MB * 15;
            exec_file << current_time << ", " << load_time << ", EXEC " << prog_name << "\n";
            current_time += load_time;

            log_system_status(current_time, "EXEC " + prog_name);
        }
    }

    trace_file.close();
    exec_file.close();
    return 0;
}
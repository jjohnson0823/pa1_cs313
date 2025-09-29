/*
	Original author of the starter code
    Tanzir Ahmed
    Department of Computer Science & Engineering
    Texas A&M University
    Date: 2/8/20
	
	Please include your Name, UIN, and the date below
	Name: Jeremiah Johnson
	UIN: 934005270
	Date: 9/22/25
*/
#include "common.h"
#include "FIFORequestChannel.h"
#include <sys/wait.h>
#include <chrono>

using namespace std;

int main (int argc, char *argv[]) {
	pid_t pid = fork();
	int status;
	if (pid == 0) {
		const char* args[4] = {"./server", "-m", "256", NULL};
		execvp(const_cast<char*>(args[0]), const_cast<char* const*>(args)); 
	}
	else {
		int opt;
		int p = 1;
		double t = 0.0;
		int e = 1;
		bool single_request = false;
		
		string filename = "";
		while ((opt = getopt(argc, argv, "p:t:e:f:")) != -1) {
			switch (opt) {
				case 'p':
					p = atoi (optarg);
					break;
				case 't':
					t = atof (optarg);
					single_request = true;
					break;
				case 'e':
					e = atoi (optarg);
					break;
				case 'f':
					filename = optarg;
					break;
			}
		}

		FIFORequestChannel chan("control", FIFORequestChannel::CLIENT_SIDE);
		
		if (single_request && filename.empty()) {
			datamsg request(p, t, e);
			char buf[MAX_MESSAGE];
			memcpy(buf, &request, sizeof(datamsg));
			chan.cwrite(buf, sizeof(datamsg));
			double reply;
			chan.cread(&reply, sizeof(double)); 
			cout << "For person " << p << ", at time " << t << ", the value of ecg " << e << " is " << reply << endl;
		}
		else if (filename.empty()) {
			ofstream outputFile("received/x1.csv"); 
			for (int i = 0; i < 1000; i++) {
				double current_time = i * 0.004;
				
				datamsg request1(p, current_time, 1);
				char buf[MAX_MESSAGE];
				memcpy(buf, &request1, sizeof(datamsg));
				chan.cwrite(buf, sizeof(datamsg));
				double reply1;
				chan.cread(&reply1, sizeof(double)); 

				datamsg request2(p, current_time, 2);
				memcpy(buf, &request2, sizeof(datamsg));
				chan.cwrite(buf, sizeof(datamsg));
				double reply2;
				chan.cread(&reply2, sizeof(double)); 
				outputFile << current_time << ", " << reply1 << ", " << reply2 << endl;
			}
			outputFile.flush();
			outputFile.close();
		}

		if (!filename.empty()) {
			MESSAGE_TYPE new_channel_req = NEWCHANNEL_MSG;
			chan.cwrite(&new_channel_req, sizeof(MESSAGE_TYPE));
			char new_chan_name[MAX_MESSAGE];
			chan.cread(new_chan_name, MAX_MESSAGE);
			FIFORequestChannel new_chan(new_chan_name, FIFORequestChannel::CLIENT_SIDE);
			filemsg fm(0, 0);
			int len = sizeof(filemsg) + (filename.size() + 1);
			char* buf2 = new char[len];
			memcpy(buf2, &fm, sizeof(filemsg));
			strcpy(buf2 + sizeof(filemsg), filename.c_str());
			new_chan.cwrite(buf2, len);
			delete[] buf2;

			auto start = chrono::high_resolution_clock::now();

			__int64_t fileSize;
			new_chan.cread(&fileSize, sizeof(__int64_t));
			ofstream outputFile(("received/" + filename).c_str(), ios::binary);
			const int CHUNK_SIZE = 256;
			for (__int64_t offset = 0; offset < fileSize; offset += CHUNK_SIZE) {
				int bytesToRead = min(CHUNK_SIZE, (int)(fileSize - offset));
				filemsg chunkMsg(offset, bytesToRead);
				int len = sizeof(filemsg) + filename.size() + 1;
				char* buf = new char[len];
				memcpy(buf, &chunkMsg, sizeof(filemsg));
				strcpy(buf + sizeof(filemsg), filename.c_str());
				new_chan.cwrite(buf, len);
				char* chunkBuffer = new char[bytesToRead]; 
				new_chan.cread(chunkBuffer, bytesToRead);
				outputFile.write(chunkBuffer, bytesToRead);
				delete[] buf;
				delete[] chunkBuffer;
			}
			outputFile.close();

			auto end = chrono::high_resolution_clock::now();
			chrono::duration<double> elapsed = end - start;
			cout << "Time taken: " << elapsed.count() << " seconds." << endl;
			MESSAGE_TYPE m = QUIT_MSG;
			new_chan.cwrite(&m, sizeof(MESSAGE_TYPE)); 
		}

		MESSAGE_TYPE m = QUIT_MSG;
		chan.cwrite(&m, sizeof(MESSAGE_TYPE));
		waitpid(pid, &status, 0);
	}

	return 0;
}
/*
********************
Susannah Lyon
Project 2A
CPSC 8140 // Mod 6
Dr. Dan Wooster
13 July 2025
********************
*/

#include <unistd.h>
#include <sys/wait.h>
#include <string.h>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <string.h>
#include "List.h"
#include "Stock.h"
#include "Market.h"
using namespace std;

#define BUFFER_SIZE 1024

int main(){
	//declare variables needed to create the pipes and fork off the child 
	int status;
	int n;
	int fd_top[2];
	int fd_bottom[2];
	pid_t pid;
	char line[80];
	char parent_str[BUFFER_SIZE];
	char child_str[BUFFER_SIZE];
	//buffers for sprintf
	char parent_buff[BUFFER_SIZE];
	char child_buff[BUFFER_SIZE];
	
	// create two pipes and check for errors
	if (pipe(fd_top) < 0) cerr << "pipe error on top pipe" << endl;
	if (pipe(fd_bottom) < 0) cerr << "pipe error on bottom pipe" << endl;
	
	// check for errors based on return value
	if ((pid = fork()) < 0){
		cerr << "fork error" << endl;
	}

   //parent process
	else if (pid > 0){      // parent process
      close(fd_top[0]);       // close read on top
      close(fd_bottom[1]);    // close write on bottom

		//variables
		Market ParentMarket; //create a variabel that is of the market class
		float parent_balance = 0;
		float available_money = 10000.00; // create var for acct balance
      string sym;
      int quantity;
		char purchaseRequest[100];
		char purchaseRequestBuff[100];
		int nextDayNumber;

		// display the currnet list of stocks
		ParentMarket.readStockFile();
		string marketStock = ParentMarket.showStocks();
		snprintf(parent_buff, sizeof(parent_buff),
			"I am the parent and I have : $%.2f and the following stocks: "
			"\n-------------------\n%s-------------------\n",
			parent_balance, marketStock.c_str());
		
		strncpy(parent_str, parent_buff, sizeof(parent_str) -1);
		n = strlen(parent_str);
		write(1, parent_str, n);

		//want to now display the string but by first extracting values of
		//the sym, quant, and avail_bal
		//place these calls inside a try/catch block in case of error
		n = read(fd_bottom[0], line, 80);
		line[n] = '\0'; 
		sym.assign(strtok(line, " "));   // parese out the ticker
		
		try{                            // parse out the quantity
			quantity = std::stoi(strtok(NULL, " "));
			available_money = std::stod(strtok(NULL, "\n"));
		}
		catch(const std::invalid_argument & e){  //catch invalid argument
			cerr << "Caught invalid_argument exception: " << e.what() << endl;
			exit(0);
		}
		catch(const std::out_of_range &e){			//catch out of range
			cerr << "Caught out of range exception: " << e.what() << endl;
			exit(0);
		}
	

		//writing the purchase request received from child
		snprintf(purchaseRequestBuff, sizeof(purchaseRequestBuff),
			"Parent: Market received request for %i shares of %s for "
			"up to $%.2f\n", quantity, sym.c_str(), available_money);
		strncpy(purchaseRequest, purchaseRequestBuff, 
			sizeof(purchaseRequest) -1);
		n = strlen(purchaseRequest);
		write(1, purchaseRequest, n);
		
		//at this point, the parent has stored the ticket, quant, and 
		// avail money to purchase a stock
		// now want to look up the stock to compare all of these metrics
		
		Stock * foundStock;
		
		//make sure it exists
		foundStock = ParentMarket.getStockBySymbol(sym);
		if (foundStock == nullptr){
			//the stock is not in the Market
			cout << "Parent: Market does not contain " << sym << endl;
			char notfound_str[80] = "0@0.00:NULL:No such stock";
			n = strlen(notfound_str);
			write(fd_top[1], notfound_str, n);
			exit(0);
		}

		//compare the quant requested to the quant avail
		int quantAvailable = foundStock->getQuantity();
		if (quantity > quantAvailable){
			cout << "Market has only "<< quantAvailable << " shares available; "
				"selling quantity available" << endl;
			
			//update the quantity to what can be bought
			quantity = quantAvailable;
		}

		//compare avail_money to the price of the purchase
		// total expense = quant * price
		float stockPrice = foundStock->getPrice();
		float totalExpense = (quantity * stockPrice);
		if (available_money < totalExpense){
			quantity = (available_money / stockPrice);
			cout << fixed << setprecision(2) << "Cost is $" << totalExpense <<
				" but client has only $" << available_money
					<< "; selling " << quantity << endl;
			
			//update the values based off of what can be bought
			totalExpense = (quantity * stockPrice);
		}
		
		//updarte the parent balance for the market
		parent_balance = parent_balance + totalExpense;

		//confirmation
		cout << fixed << setprecision(2) << "Parent: Confirming " 
			<< quantity << " shares @ " << stockPrice << " of " 
			<< sym << ": " << foundStock->getName() 
			<<" for $" << totalExpense << endl << endl;
	
		// need to update the child with the purchase outcome
		// format num_sold@cost_per_share:ticker:full_name_of_stock
		ostringstream purchase_string;
		purchase_string << quantity << "@" << stockPrice << ":" << sym
			<< ":" << foundStock->getName();

		//buffer for the string
		char purchase_buff[80];

		// send to child
		strncpy(purchase_buff, purchase_string.str().c_str(), 
			sizeof(purchase_buff));
		purchase_buff[sizeof(purchase_buff) - 1] = '\0';

		n = strlen(purchase_buff);
		write(fd_top[1], purchase_buff, n);
		
		//wait for child to exit
		waitpid(pid, &status, 0);

		//update the stock market and then display the new quants
		int finalQuant = quantAvailable - quantity;
		ParentMarket.getStockBySymbol(sym)->setQuantity(finalQuant);
		ParentMarket.readStockFile();
		string updatedStock = ParentMarket.showStocks();
		snprintf(parent_buff, sizeof(parent_buff),
			"I am the parent and I have : $%.2f and the following stocks: "
			"\n-------------------\n%s-------------------\n",
			parent_balance, updatedStock.c_str());
		
		strncpy(parent_str, parent_buff, sizeof(parent_str) -1);
		n = strlen(parent_str);
		write(1, parent_str, n);
	
		//ok, before parent exits want to increment the day
		// and then write the new output to a newfilei

		//increment the day
		nextDayNumber = ParentMarket.nextDay();

		// now write to a new file
		ParentMarket.writeStockFile(nextDayNumber);

		// parent exits
		exit(0);
  }

  //child process
	else{                 // child process
		
		//sleep for one second to allow the parent display to occur
		sleep(1);
		
		//close unused ends of pipes
		close(fd_top[1]);       // close write on top
   	close(fd_bottom[0]);    // close read on bottom
	
		//variables
		float available_money = 10000.00; // create var for acct balance
		List <Stock> stockList; //create a templated stock list
		char sym[4];
		string quantity;
		char request_buff[100];
		double price;
		string ticker;
		string stockName;
		int num_sold;

		//display current stockList
		string stockDisplay = stockList.display();
		snprintf(child_buff, sizeof(child_buff),
			"Child: I have $%.2f and the following stocks: "
			"\n-------------------\n%s\n-------------------\n\n",
			available_money, stockDisplay.c_str());
		
		strncpy(child_str, child_buff, sizeof(child_str) - 1);
		n = strlen(child_str);
		write(1, child_str,n);

		// prompt the user for purchase info
		cout <<"Child: What stock should client buy (provide valid ticker"
			"symbol)? ";
		// store the value
		cin >> sym;
		n = strlen(sym);
		sym[n] = '\0';
		cout << "Child: How many should client buy? (must be integer value) ";
		cin >> quantity;
		cout << endl;
		
		//build a string to send the purchase request
		//std::ostringstream send_string (std::ostringstream::ate);
		ostringstream send_string;
		send_string << sym << " " << quantity << " " << available_money << " " ;
		
		//making a string out of send_string and placing into char buff
		strncpy(request_buff, send_string.str().c_str(), sizeof(request_buff) - 1);
		n = strlen(request_buff);
		//send to request to parent
		write(fd_bottom[1], request_buff, n);

		//recieve the parent's purhcase confirmation and update values
		// format num_sold@cost_per_share:ticker:full_name_of_stock
		//clear the line buffer
		bzero(line, sizeof(line));
		n = read(fd_top[0], line, 80);
		line[n] = '\0';

		if (strcmp(line, "0@0.00:NULL:No such stock")== 0){
			exit(0);
		}
		
		try{
			num_sold = std::stoi(strtok(line, "@"));
			price = std::stod(strtok(NULL, ":"));
		}
		catch(const std::invalid_argument & e){  //catch invalid argument
			cerr << "Caught invalid_argument exception: " << e.what() << endl;
			exit(0);
		}
		catch(const std::out_of_range &e){        //catch out of range
			cerr << "Caught out of range exception: " << e.what() << endl;
			exit(0);
		}

		ticker.assign(strtok(NULL, ":"));
		stockName.assign(strtok(NULL, "\n"));
		
		//update avail money
		available_money = available_money - (price*num_sold);

		//make new stock object with this info
		Stock newStock(stockName, ticker, num_sold, price);
		stockList.insert(newStock);

		// display an updated list of stock
		//updated buff creation
		char updated_buff[BUFFER_SIZE];
		char updated_str[BUFFER_SIZE];
      string updatedDisplay = stockList.display();
      snprintf(updated_buff, sizeof(updated_buff),
         "Child: clinet now has $%.2f and the following stocks: "
         "\n-------------------\n%s-------------------\n\n",
         available_money, updatedDisplay.c_str());
    
      strncpy(updated_str, updated_buff, sizeof(updated_str) - 1); 

      n = strlen(updated_str);
      write(1, updated_str,n);

		exit(0);
  }
}	

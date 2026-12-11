IP/network
- ifconfig - network interfaces
- ifconfig en0 - wifi interface details
- ipconfig getiaddr en0 - local IP
- ipconfig getoption en0 subnet_mask - wifi subnet mask
- ipconfig getoption en0 router - router ip
- networksetup -listallhardwareports - interfaces to hardware ports
- networksetup -getinfo Wi-Fi - wifi config

Connectivity
- ping 192.168.2.1 - connectivity to router
- ping -c 4 google.com - send 4 test packets
- traceroute google.com - see the hops packets take
- traceroute -n 8.8.8.8 - trace route without DNS
- arp -a - view local ip-to-mac mappings

DNS 
- nslookup google.com - look up a domain
- dig google.com - detailed DNS query
- dig A google.com - IPv4 records
- dig AAA google.com - IPv6 records

Routing
- netstat -rn - display routing table
- route -n get default - default gateway
- route -n get 8.8.8.8 - route to destination
- netstat -s - network statistics

Ports
- losf -i - network connections
- losf -i :443 - connections using port 443
- netstat -an - network sockets
- netstat -an \| grep LISTEN - all listening sockets
- nc -vz google.com 443 - connectivity to port 443

Packet Capturing
- sudo tcpdump -i en0 - capture all wifi packets
- sudo tcpdump -i en0 port 53 - all DNS traffic
- sudo tcpdump -i en0 icmp - all ICMP traffic
- sudo tcpdump -i en0 port 443 - all port 443 traffic

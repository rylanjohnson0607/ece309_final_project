# Final Project Design Log

**Author:** · **Rylan Johnson**

**Instructor Code For P2 & P3**

**AI tools used : ChatGPT for debugging code, and helping understand the general scope of the project, setting project up**

## 1\. LRU cache: why get and put are O(1)

Saying A \<-\> B \<-\> C and you get(“B”) it hits and moves B to the front so the pointer changes for that are

| Step | Pointer change | What it does |
| :---- | :---- | :---- |
| 1 | A.next \= C | Makes A skip over B. |
| 2 | C.prev \= A | Links C back to A, detaching B. |
| 3 | B.prev \= nullptr | Gives B no previous node because it’s going to the front. |
| 4 | B.next \= A | Links B to the old head. |
| 5 | A.prev \= B | Links the old head back to B. |
| 6 | head\_ \= B | Makes B the new head. |

Starting with a full cache ordered A \<-\> B \<-\> C, calling put("D", value) evicts C and moves D to the front, giving D \<-\> A \<-\> B. The pointer changes for this are listed below.

| Step | Pointer or map change | What it does |
| :---- | :---- | :---- |
| 1 | B.next \= nullptr | Detaches C from the end of the list. |
| 2 | tail\_ \= B | Makes B the least recently used node. |
| 3 | Remove C from map\_ | Removes the key and its stored pointer to C. |
| 4 | Delete C | Frees the evicted node. |
| 5 | Create D with prev and next set to nullptr | Starts D with no links. |
| 6 | Add D to map\_ | Stores the new key and its pointer to D. |
| 7 | D.prev \= nullptr | Sets D's previous pointer for its position at the front. |
| 8 | D.next \= A | Links D to the old head. |
| 9 | A.prev \= D | Links the old head back to D. |
| 10 | head\_ \= D | Makes D the most recently used node. |

When get() hits a middle node, the hash map finds it in expected O(1), and then we use a fixed number of pointer reassignments. With an evicting put(), tail can tell us exactly what node to evict, and then we can remove it in a constant number of hash map operations and pointer reassignments. This makes put() expected amortized O(1) because hash map search is expected O(1) and insertion is expected amortized O(1). 

## 2\. Heap and top\_k

top\_k will have to go through all n values to build the heap. But the heap itself only holds k values. Once the heap is full, checking its smallest value will only take O(1). If the new value to add is higher, then you need to push and pop, which will take O(log k). This makes the worst case O(n log k), while a full sort would take O(n log n).

| Method | Input size | Time (ms) |
| :---- | :---- | :---- |
| top\_k (k \= 10\) | 100,000 random numbers | 15.7544 |
| std::sort (full sort) | 100,000 random numbers | 103.539 |

## 3\. BST height

| Insertion order | Number of IDs | BST height (nodes) |
| :---- | :---- | :---- |
| Ordered | 1,000 | 1,000 |
| Shuffled | 1,000 | 21 |

Sequential IDs make the tree degenerate because they are inserted from beginning to end, and inserting an ordered ID set causes a new level with every insertion due to the inherent sorted nature of BSTs. This causes find to become a linear search and take O(n) time, which defeats the purpose of the BST. To fix this, you would implement a self-balancing BST.

## 4\. Three colors in DFS

We need to use three colors because a node can be in progress on the current path, or visited and already finished. The three colors allow the program to only detect a cycle if an edge leads back to an unfinished node on the current path, causing an actual requirement loop.

      A  
    /    \\  
  B     C  
    \\    /  
     D

Two color traversal   
White \- unvisited  
Black \- visited 

| Step | A | B | C | D | What it means |
| :---- | :---- | :---- | :---- | :---- | :---- |
| 0\. Before DFS | White | White | White | White | All nodes are unvisited. |
| 1\. Enter A | Black | White | White | White | A is marked visited. |
| 2\. Follow A to B | Black | Black | White | White | B is marked visited. |
| 3\. Follow B to D | Black | Black | White | Black | D is marked visited. |
| 4\. Finish D and B | Black | Black | White | Black | D and B stay black after finishing. |
| 5\. Follow A to C | Black | Black | Black | Black | C is marked visited. |
| 6\. Check C to D | Black | Black | Black | Black | D is already black. If every revisit is treated as a cycle, this gives a false alarm. |

## 5\. Inverted index vs. linear scan

| documents | index (ms/query) | linear (ms/query) | linear / index |
| :---- | :---- | :---- | :---- |
| 100 | 0.133649 | 1.79034 | 13.40x |
| 1,000 | 0.563359 | 16.8334 | 29.88x |
| 5,000 | 2.57685 | 88.481 | 34.34x |

## The trend shows that the larger the number of documents becomes, the larger the improvement is compared to linear search. The improvement seems to flatten out, though, since the speedup increases more slowly at larger document counts.

## 6\. Threat model

The default policy chain tries to protect against the model requesting commands that are outside of its allowlist or that contain patterns that can allow it to get elevated permissions. It also allows the user to decide whether or not the AI can run certain commands. The issue with Python 3 is that our program never takes into account what the Python script does. It could read or change files that Python can access if the user decides to run the script.

## 7\. What I would design differently

I thought about it and the minheap could be further optimized if you track data modifications between sorting’s. You can store the minheap and reuse it if the heap has fewer than k values you just add the new value, and if it’s full and the new value is above the lowest one you drop the lowest and add the new one. If the new value is at or below the lowest one you can just reuse the minheap as it is and save time, but this would come at the cost of more storage and having to keep track of changes like one of the top k values getting removed, since then you might have to rebuild it.
function getSheetByNameOrCreate(name){
  var sheet_id = '1gnFWRx7QyEdSsb4K-jpu47LD0hMXZVsUpQQf4tcjHF4';
  var book = SpreadsheetApp.openById(sheet_id);
  var sheet = book.getSheetByName(name);
  if (sheet != null) return sheet;
  sheet = book.insertSheet()
  Logger.log( "create gs "+name );
  sheet.setName(name)
  return sheet
}

function doGet(e) {
//  e = {"contextPath":"","parameter":{"sheet":"ttt","data":"test  test1\ntest  test2\ntest  test3\ntest  test4\ntest  test5\ntest  test6\ntest  test7\ntest  test8\ntest  test9\ntest  test10\ntest  test11\ntest  test12",'transaction':'test'},"parameters":{"sheet":["ttt"],"data":["test  test1\ntest  test2\ntest  test3\ntest  test4\ntest  test5\ntest  test6\ntest  test7\ntest  test8\ntest  test9\ntest  test10\ntest  test11\ntest  test12"]},"queryString":"sheet=ttt&data=test++test1%0Atest++test2%0Atest++test3%0Atest++test4%0Atest++test5%0Atest++test6%0Atest++test7%0Atest++test8%0Atest++test9%0Atest++test10%0Atest++test11%0Atest++test12","contentLength":-1}
  Logger.log( JSON.stringify(e) );  // view parameters
  
  if (!e || e.parameter == 'undefined') {
    return ContentService.createTextOutput('No Parameters');
  }

  var sheet = getSheetByNameOrCreate(e.parameter.sheet || 'default')
  var transaction = e.parameter.transaction || ''

  if (e.parameter.clearData === 'true') { // added parameter to clear data
    sheet.getDataRange().clear(); // clear all data in the sheet
    result = 'All data cleared';
    return ContentService.createTextOutput('ok');
  }

  if (e.parameter.function == 'transaction_start' && transaction) {
    // Delete all rows where the 6th column matches the current transaction
    var dataRange = sheet.getDataRange();
    var data = dataRange.getValues();
    for (var i = data.length - 1; i >= 0; i--) {
      if (data[i][5] == transaction) {
        sheet.deleteRow(i + 1);
      }
    }
    return ContentService.createTextOutput('start');
  }

  if (e.parameter.function == 'transaction_end' && transaction && e.parameter.count) {
    // Return the number of rows where the 6th column matches the current transaction
    var dataRange = sheet.getDataRange();
    var data = dataRange.getValues();
    var count = 0;
    for (var i = 0; i < data.length; i++) {
      if (data[i][5] == transaction) {
        count++;
      }
    }

    if (count!=parseInt(e.parameter.count)){
      return ContentService.createTextOutput('error');  
    }

    // Clear the 6th column where the code matches the current transaction
    var dataRange = sheet.getDataRange();
    var data = dataRange.getValues();
    for (var i = 0; i < data.length; i++) {
      if (data[i][5] == transaction) {
        sheet.getRange(i + 1, 6).clearContent();
      }
    }
    return ContentService.createTextOutput('ok');
  }
  
  if (e.parameter.data != 'undefined'){
    // var newRow = sheet.getLastRow() + 1;						
    // var rowData = e.parameter.data.split(",\t");
    // Logger.log(JSON.stringify(rowData));
    // var newRange = sheet.getRange(newRow, 1, 1, rowData.length);
    // newRange.setValues([rowData]);

    var newRow = sheet.getLastRow() + 1;
    var rows = e.parameter.data.split("\n");
    for(let row of rows){
      let rowData = row.split(",\t");
      if (rowData.length==1){
        rowData=rowData[0].split(", ")
      }
      rowData=rowData.map(function(value) {
        return value.trim()
      });
      rowData[5] = transaction; // Set the 6th column to the transaction ID
      var newRange = sheet.getRange(newRow, 1, 1, rowData.length);
      newRange.setValues([rowData]);
      newRow+=1
    }
    return ContentService.createTextOutput('ok');
  }

  return ContentService.createTextOutput('error');
}
